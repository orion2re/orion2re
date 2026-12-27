#include "pch.h"

#include "doctest/doctest.h"
#include "../fixtures/game_state.h"
#include "game/tactical_motion.h"

namespace {
    struct s_combat_state : test::s_game_state {
        test::s_saved_value<s_combat_data*> saved_combat{MOX::combat_data};
        test::s_saved_value<s_missile*> saved_missiles{MOX::missile};
        test::s_saved_value<int16_t> saved_count{MOX::combat_total_ship_count};
        test::s_saved_value<decltype(MOX::super_fast_flag)> saved_fast{MOX::super_fast_flag};
        test::s_saved_value<decltype(MOX::speedx2_flag)> saved_x2{MOX::speedx2_flag};
        test::s_saved_value<decltype(MOX::net_flag)> saved_net{MOX::net_flag};
        test::s_saved_value<decltype(MOX::apply_damage_to_planet)> saved_damage{MOX::apply_damage_to_planet};
        test::s_saved_value<int16_t> saved_current{MOX::cur_ship};
        test::s_saved_value<decltype(MOX::cur_combat_x)> saved_view_x{MOX::cur_combat_x};
        test::s_saved_value<decltype(MOX::cur_combat_y)> saved_view_y{MOX::cur_combat_y};
        test::s_saved_value<int16_t> saved_width{MOX::combat_grid_width};
        test::s_saved_value<int16_t> saved_height{MOX::combat_grid_height};
        test::s_saved_value<game::owner_slot> saved_attacker{MOX::attacking_faction};
        test::s_saved_value<game::owner_slot> saved_defender{MOX::defending_faction};
        test::s_saved_value<decltype(MOX::combat_init)> saved_initiative{MOX::combat_init};
        test::s_saved_value<int16_t> saved_turn{MOX::combat_turn};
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
            MOX::attacking_faction = game::owner_slot{0};
            MOX::defending_faction = game::owner_slot{1};
            MOX::combat_init = 0;
            MOX::combat_turn = 1;
            MOX::dont_draw_ship = -1;
            MOX::missile_warning = 0;
            MOX::auto_msl_warning_off = 1;
            MOX::order_info_flag = 0;
            game::current_state.player_count = 2;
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
                ship.officer_id = game::NO_LEADER;
                ship.movement_left = 20;
            }
            combat[0].unit_status = 5;
            combat[1].owner = game::owner_slot{0};
            combat[2].owner = game::owner_slot{1};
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
            missiles[3].owner = game::owner_slot{1};
            missiles[3].source_unit_idx = 2;
            missiles[3].target_unit_idx = 1;
            missiles[3].x = missiles[3].y = 210;
            missiles[3].is_active = 1;
        }
    };
} // namespace

DOCTEST_TEST_CASE("Auto skips beams that cannot damage planetary defenses") {
    s_combat_state state;
    test::s_saved_value saved_colony{MOX::cmbt_colony_id};
    test::s_saved_value saved_damper_ratio{CMBTFIRE::damper_field_ratio};
    MOX::cmbt_colony_id = 0;
    MOX::combat_total_ship_count = 2;
    CMBTFIRE::damper_field_ratio = 25;
    state.colonies[0].buildings[BUILDING_GROUND_BATTERIES] = 1;
    auto& planet = state.combat[0];
    planet.unit_status = 0;
    planet.owner = 1;
    planet.x = 12;
    planet.shield_arc_max = 7;
    planet.shield_arc_current[0] = 10;
    planet.shield_arc_current[1] = 7;

    state.Set_Beam(0, 1);
    auto& beam = TECHDATA::weapons[WEAPON_LASER_CANNON];
    beam.natural_mods |= WEAPON_NATURAL_FLAG_NO_RANGE_DISSIPATION;
    auto& slot = state.combat[1].weapons[0];
    int32_t score;

    DOCTEST_SUBCASE("the live shield absorbs the full hit") {
        DOCTEST_CHECK(CMBTAI::Get_Current_Ship_Target(1, -1, &score) == -1);
    }
    DOCTEST_SUBCASE("shield piercing does not bypass planetary absorption") {
        slot.specials = WEAPON_MOD_FLAG_SHIELD_PIERCING;
        DOCTEST_CHECK(CMBTAI::Get_Current_Ship_Target(1, -1, &score) == -1);
    }
    DOCTEST_SUBCASE("anti-shield beams cannot damage installations") {
        planet.shield_arc_current[0] = 0;
        beam.natural_mods |= WEAPON_NATURAL_FLAG_ANTI_SHIELD;
        DOCTEST_CHECK(CMBTAI::Get_Current_Ship_Target(1, -1, &score) == -1);
    }
    DOCTEST_SUBCASE("a stronger beam can still target the planet") {
        beam.max_damage = 22;
        DOCTEST_CHECK(CMBTAI::Get_Current_Ship_Target(1, -1, &score) == 0);
    }
    DOCTEST_SUBCASE("Damper Field rounds each hit down after planetary absorption") {
        struct_::Set_Bit_Field(planet.special_device_flags, SPECIAL_DAMPER_FIELD);
        DOCTEST_CHECK(CMBTAI::Get_Current_Ship_Target(1, -1, &score) == -1);

        beam.max_damage = 22;
        DOCTEST_CHECK(CMBTAI::Get_Current_Ship_Target(1, -1, &score) == 0);
    }
}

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

DOCTEST_TEST_CASE("arena rotation advances pursuers before impact and skips a retargeted hit") {
    std::array<s_combat_data, 3> units{};
    std::vector<s_missile> flyers(MAX_COMBAT_FLYERS);
    auto arena = std::make_unique<game::s_combat_context>();
    arena->combat_data = units.data();
    arena->missile = flyers.data();
    arena->combat_total_ship_count = units.size();
    units[1].facing_dir = 15;
    units[1].current_speed = 1;
    for (int i : {2, 6}) {
        flyers[i].type = WEAPON_NUCLEAR_MISSILE;
        flyers[i].target_unit_idx = 1;
        flyers[i].speed = 80;
    }
    struct s_effects {
        std::vector<int>& order;
        bool move_flyer(game::s_combat_context&, int16_t index, int16_t, int16_t, int16_t speed) const {
            DOCTEST_CHECK(speed == 400);
            order.push_back(index);
            return true;
        }
        void resolve_flyer(game::s_combat_context& combat, int16_t index, int16_t, int16_t) const {
            order.push_back(-index);
            combat.missile[6].target_unit_idx = 2;
        }
        bool is_dead(const game::s_combat_context&, int16_t) const { return false; }
        void defensive_fire(game::s_combat_context&, int16_t, int16_t, int16_t, int16_t, int16_t) const {
            order.push_back(102);
        }
    };
    std::vector<int> order;
    const auto live_turn = game::current_combat.combat_turn;
    const auto live_units = game::current_combat.combat_data;
    CMBTMOV1::Rotate_Tactical_Unit(*arena, 1, 0, 210, 210, s_effects{order},
        [&] { order.push_back(100); }, [&] { order.push_back(101); });
    DOCTEST_CHECK(order == std::vector<int>{100, 2, 6, 101, -2, 102});
    DOCTEST_CHECK((units[1].facing_dir == 0));
    DOCTEST_CHECK((flyers[6].target_unit_idx == 2));
    DOCTEST_CHECK(game::current_combat.combat_turn == live_turn);
    DOCTEST_CHECK(game::current_combat.combat_data == live_units);
}

DOCTEST_TEST_CASE("supplied flyer travel resolves interceptors before the parent clamps its approach") {
    auto world = std::make_unique<game::s_game_state>();
    auto arena = std::make_unique<game::s_combat_context>();
    std::array<s_combat_data, 2> units{};
    std::vector<s_missile> flyers(MAX_COMBAT_FLYERS);
    arena->combat_data = units.data();
    arena->combat_total_ship_count = units.size();
    arena->missile = flyers.data();
    units[1].size_class = SHIP_SIZE_SMALL;
    flyers[0].type = WEAPON_NUCLEAR_MISSILE;
    flyers[0].target_unit_idx = 1;
    flyers[0].travel_dist = 20;
    flyers[5].type = WEAPON_INTERCEPTOR;
    flyers[5].target_is_missile = 1;
    flyers[5].target_unit_idx = 0;
    flyers[5].travel_dist = 20;
    constexpr int16_t ordnance[15]{};
    const auto live = game::current_combat.missile;
    const auto live_bearing = game::current_combat.incoming_valid[0];
    const CMBTMIS::s_missile_travel_effects effects{
        *+[](game::s_game_state&, game::s_combat_context& combat, int16_t index, int16_t x, int16_t y) {
            DOCTEST_CHECK(index == 5);
            DOCTEST_CHECK(x == 10);
            DOCTEST_CHECK(y == 0);
            DOCTEST_CHECK((combat.missile[0].x == 10));
            combat.missile[index].type = 0;
        },
        *+[](game::s_combat_context&, int16_t) { DOCTEST_FAIL("non-dissipating flyer retired"); },
    };
    DOCTEST_CHECK(CMBTMIS::Move_Missile(*world, *arena, ordnance, 0, 10, 0, 10, effects) == 1);
    DOCTEST_CHECK((flyers[5].type == 0));
    DOCTEST_CHECK((flyers[0].x == 7));
    DOCTEST_CHECK((flyers[0].travel_dist == 10));
    const auto [x, y] = CMBTMIS::Missile_Approach_Point(*arena, 0);
    DOCTEST_CHECK(arena->incoming_valid[0]);
    DOCTEST_CHECK(x == 0);
    DOCTEST_CHECK(y == 0);
    DOCTEST_CHECK(game::current_combat.missile == live);
    DOCTEST_CHECK(game::current_combat.incoming_valid[0] == live_bearing);
}

DOCTEST_TEST_CASE("arena translation resolves effects at the fixed step and stops after lethal fire") {
    std::array<s_combat_data, 2> units{};
    std::vector<s_missile> flyers(MAX_COMBAT_FLYERS);
    auto arena = std::make_unique<game::s_combat_context>();
    arena->combat_data = units.data();
    arena->missile = flyers.data();
    arena->combat_total_ship_count = units.size();
    struct s_effects {
        std::vector<int16_t>& fire_x;
        bool move_flyer(game::s_combat_context&, int16_t, int16_t, int16_t, int16_t) const { return false; }
        void resolve_flyer(game::s_combat_context&, int16_t, int16_t, int16_t) const {}
        bool is_dead(const game::s_combat_context& combat, int16_t unit) const {
            return combat.combat_data[unit].unit_status == 5;
        }
        void defensive_fire(game::s_combat_context& combat, int16_t unit,
            int16_t x, int16_t, int16_t, int16_t) const {
            fire_x.push_back(x);
            if (fire_x.size() == 2) combat.combat_data[unit].unit_status = 5;
        }
    };
    std::vector<int16_t> fire_x, frames;
    CMBTMOV1::Translate_Tactical_Unit(*arena, 1, 0, 0, 20, 0, 0, 0, s_effects{fire_x},
        [&](int16_t x, int16_t, int16_t, bool) { frames.push_back(x); });
    DOCTEST_CHECK(fire_x == std::vector<int16_t>{2, 8});
    DOCTEST_CHECK(frames == std::vector<int16_t>{2, 4, 6, 8});
    DOCTEST_CHECK(units[1].unit_status == 5);
}

DOCTEST_TEST_CASE("rejected movement preserves display state and rules RNG in every mode") {
    for (int mode = 0; mode < 4; ++mode) {
        for (int super_fast = 0; super_fast < 2; ++super_fast) {
            for (int shields = 0; shields < 2; ++shields) {
                s_combat_state state;
                state.Set_Mode(mode);
                MOX::super_fast_flag = (int16_t)super_fast;
                MOX::shields_flag = (int16_t)shields;
                MOX::combat_grid[16][10] = 2;
                const uint32_t seed = game_random::Get_Random_Seed();

                DOCTEST_CAPTURE(mode);
                DOCTEST_CAPTURE(super_fast);
                DOCTEST_CAPTURE(shields);
                DOCTEST_CHECK(CMBTMOV1::Move_Ship(1, 16, 10, 0) == 0);
                DOCTEST_CHECK(MOX::shields_flag == shields);
                DOCTEST_CHECK(MOX::dont_draw_ship == -1);
                DOCTEST_CHECK((state.combat[1].x == 10));
                DOCTEST_CHECK((state.combat[1].y == 10));
                DOCTEST_CHECK((state.combat[1].movement_left == 20));
                DOCTEST_CHECK(game_random::Get_Random_Seed() == seed);
            }
        }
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

DOCTEST_TEST_CASE("missile beam attacks ignore ship equipment at the matching slot") {
    test::s_saved_value saved_displacement_chance{CMBTFIR2::combat_bonus.displacement_device_beam_miss_percent};
    for (int displacement = 0; displacement < 2; ++displacement) {
        s_combat_state state;
        state.Set_Target_Stack(3);
        state.Set_Beam(0, 1);
        if (displacement != 0) {
            state.combat[3].special_device_flags[SPECIAL_DISPLACEMENT_DEVICE / 8] |=
                (uint8_t)(1u << (SPECIAL_DISPLACEMENT_DEVICE % 8));
        }
        CMBTFIR2::combat_bonus.displacement_device_beam_miss_percent = 100;
        const uint32_t expected_seed = state.Seed_After_Rolls(1);

        DOCTEST_CAPTURE(displacement);
        CMBTFIRE::Fire_Ship(1, 200, 200, 3, 210, 210, TARGET_TYPE_MISSILE);

        DOCTEST_CHECK((state.missiles[3].quantity == 2));
        DOCTEST_CHECK((state.combat[1].weapons[0].shots_left == 0));
        DOCTEST_CHECK(game_random::Get_Random_Seed() == expected_seed);
    }
}

DOCTEST_TEST_CASE("beam attacks accept missile slots beyond the combat ship array") {
    s_combat_state state;
    state.Set_Target_Stack(3);
    state.Set_Beam(0, 1);
    constexpr int16_t missile_idx = MAX_COMBAT_FLYERS - 1;
    static_assert(missile_idx >= MAX_COMBAT_SHIPS);
    state.missiles[missile_idx] = state.missiles[3];
    state.missiles[3] = {};
    const uint32_t expected_seed = state.Seed_After_Rolls(1);

    CMBTFIRE::Fire_Ship(1, 200, 200, missile_idx, 210, 210, TARGET_TYPE_MISSILE);

    DOCTEST_CHECK((state.missiles[missile_idx].quantity == 2));
    DOCTEST_CHECK((state.combat[1].weapons[0].shots_left == 0));
    DOCTEST_CHECK(game_random::Get_Random_Seed() == expected_seed);
}

DOCTEST_TEST_CASE_FIXTURE(s_combat_state, "supplied beam shot matches live enveloping and reflected autofire") {
    Set_Beam(0, 1);
    auto& weapon = combat[1].weapons[0];
    weapon.specials = WEAPON_MOD_FLAG_AUTO_FIRE | WEAPON_MOD_FLAG_ENVELOPING;
    TECHDATA::weapons[WEAPON_LASER_CANNON].natural_mods |= WEAPON_NATURAL_FLAG_NO_RANGE_DISSIPATION;
    test::s_saved_value mount{CMBTFIRE::mount_dmg[CMBTFIRE::HIGH_ENERGY_FOCUS_ABSENT]};
    CMBTFIRE::mount_dmg[CMBTFIRE::HIGH_ENERGY_FOCUS_ABSENT].nomod = 100;
    test::s_saved_value bonus{CMBTFIR2::combat_bonus};
    CMBTFIR2::combat_bonus.reflection_field_strength = 255;
    test::s_saved_value nebula{MOX::in_nebula_flag};
    MOX::in_nebula_flag = 0;

    bool reflects = false;
    DOCTEST_SUBCASE("direct sub-shots hit all four arcs") {}
    DOCTEST_SUBCASE("reflected sub-shots return as one hit") {
        struct_::Set_Bit_Field(combat[2].special_device_flags, SPECIAL_REFLECTION_FIELD);
        reflects = true;
    }

    auto world = std::make_unique<game::s_game_state>(game::current_state);
    auto arena = std::make_unique<game::s_combat_context>();
    std::array<s_combat_data, 3> units{combat[0], combat[1], combat[2]};
    arena->combat_data = units.data();
    arena->combat_total_ship_count = units.size();
    const CMBTFIRE::s_unit_beam_geometry geometry{
        CMBTAI::Range_To_Ship(1, 2),
        CMBTFIRE::Facing_Shield(CMBTDRW1::Relative_Bearing(2, 1)),
        CMBTFIRE::Facing_Shield(CMBTDRW1::Relative_Bearing(1, 2)),
    };
    const auto seed = game_random::Get_Random_Seed();
    const auto shot = CMBTFIRE::Fire_Unit_Beam_Shot(*world, *arena, 1, 0, 2, geometry, MOX::ordnance_bonus, {});
    DOCTEST_CHECK((weapon.shots_left == 1));
    DOCTEST_CHECK((combat[1].armor_remaining == 1000));
    DOCTEST_CHECK((combat[2].armor_remaining == 1000));
    DOCTEST_CHECK(game_random::Get_Random_Seed() == seed);
    DOCTEST_CHECK((units[1].weapons[0].shots_left == 0));
    DOCTEST_CHECK(shot.target_damage == (reflects ? 0 : 240));
    DOCTEST_CHECK(shot.source_damage == (reflects ? 60 : 0));
    DOCTEST_CHECK((units[1].armor_remaining == (reflects ? 940 : 1000)));
    DOCTEST_CHECK((units[2].armor_remaining == (reflects ? 1000 : 760)));
    DOCTEST_CHECK(world->random_seed == Seed_After_Rolls(reflects ? 7 : 15));

    CMBTFIRE::Fire_Ship(1, 200, 200, 2, 340, 200, TARGET_TYPE_SHIP);
    DOCTEST_CHECK((combat[1].armor_remaining == units[1].armor_remaining));
    DOCTEST_CHECK((combat[2].armor_remaining == units[2].armor_remaining));
    DOCTEST_CHECK((weapon.shots_left == 0));
    DOCTEST_CHECK(game_random::Get_Random_Seed() == world->random_seed);
}

DOCTEST_TEST_CASE_FIXTURE(s_combat_state, "private beam action matches live slot gating, refill and decloak") {
    for (int slot = 0; slot < 6; ++slot) Set_Beam(slot, 1);
    auto& source = combat[1];
    auto& target = combat[2];
    target.x = 25;
    source.special_status_flag = 1;
    source.weapons[0].active = 0;
    source.weapons[1].arc = WEAPON_FIRING_ARC_NONE;
    source.weapons[2].ammo = 0;
    source.weapons[3].specials = WEAPON_MOD_FLAG_POINT_DEFENSE;
    source.weapons[4].status = 1;
    source.weapons[4].shots_left = 0;
    source.weapons[4].count = 2;
    source.weapons[5].status = 2;

    auto world = std::make_unique<game::s_game_state>(game::current_state);
    auto arena = std::make_unique<game::s_combat_context>();
    std::array<s_combat_data, 3> units{combat[0], source, target};
    arena->combat_data = units.data();
    arena->combat_total_ship_count = units.size();
    const auto bearing = CMBTDRW1::Relative_Bearing(1, 2);
    const CMBTFIRE::s_unit_beam_geometry geometry{
        CMBTAI::Range_To_Ship(1, 2), CMBTFIRE::Facing_Shield(CMBTDRW1::Relative_Bearing(2, 1)),
        CMBTFIRE::Facing_Shield(bearing),
    };
    DOCTEST_REQUIRE(geometry.range == 5);
    const auto seed = game_random::Get_Random_Seed();
    const auto result = CMBTFIRE::Fire_Unit_Beams(*world, *arena, 1, 2, CMBTDRW1::Get_Weapon_Arc(bearing),
        geometry, MOX::ordnance_bonus, {});
    DOCTEST_CHECK(result.shots_fired == 3);
    DOCTEST_CHECK(result.target_death == 0);
    DOCTEST_CHECK(result.last_slot_fired);
    for (int slot = 0; slot < 4; ++slot) DOCTEST_CHECK(units[1].weapons[slot].shots_left == 1);
    for (int slot = 4; slot < 6; ++slot) {
        DOCTEST_CHECK(units[1].weapons[slot].shots_left == 0);
        DOCTEST_CHECK(units[1].weapons[slot].status == 0);
    }
    DOCTEST_CHECK(units[1].special_status_flag == 2);
    DOCTEST_CHECK((units[2].armor_remaining < target.armor_remaining));
    DOCTEST_CHECK(source.special_status_flag == 1);
    DOCTEST_CHECK(game_random::Get_Random_Seed() == seed);

    DOCTEST_CHECK(CMBTFIRE::Fire_Ship(1, 200, 200, 2, 500, 200, TARGET_TYPE_SHIP) == 1);
    DOCTEST_CHECK((source.special_status_flag == units[1].special_status_flag));
    DOCTEST_CHECK((target.armor_remaining == units[2].armor_remaining));
    DOCTEST_CHECK(game_random::Get_Random_Seed() == world->random_seed);
}

DOCTEST_TEST_CASE_FIXTURE(s_combat_state, "private beam action stops at a lethal hit without retiring the target") {
    Set_Beam(0, 2);
    Set_Beam(1, 1);
    auto world = std::make_unique<game::s_game_state>(game::current_state);
    auto arena = std::make_unique<game::s_combat_context>();
    std::array<s_combat_data, 3> units{combat[0], combat[1], combat[2]};
    arena->combat_data = units.data();
    arena->combat_total_ship_count = units.size();
    auto& target = units[2];
    target.armor_remaining = 0;
    target.structure_max = 1;
    target.drive_current_hits = 0;
    target.ftl_type = DRIVE_NO_DRIVE;
    target.marine_count = 0xFF;

    const auto result = CMBTFIRE::Fire_Unit_Beams(*world, *arena, 1, 2, WEAPON_FIRING_ARC_ALL_SECTORS,
        {2, 0, 0}, MOX::ordnance_bonus, {});
    DOCTEST_CHECK(result.shots_fired == 1);
    DOCTEST_CHECK(result.target_death == 1);
    DOCTEST_CHECK((target.structure_damage == 1));
    DOCTEST_CHECK(target.unit_status == 0);
    DOCTEST_CHECK(units[1].weapons[0].shots_left == 1);
    DOCTEST_CHECK(units[1].weapons[1].shots_left == 1);
    DOCTEST_CHECK((combat[2].structure_damage == 0));
}

DOCTEST_TEST_CASE("beam target visuals distinguish projectile slots from ship slots") {
    s_combat_state state;
    state.combat[3].facing_dir = 13;
    state.combat[3].size_class = 5;

    for (int16_t target : {int16_t{3}, int16_t{MAX_COMBAT_FLYERS - 1}}) {
        int16_t facing = -1;
        int16_t size_class = -1;
        BEAMS::Get_Beam_Target_Visuals(target, true, &facing, &size_class);
        DOCTEST_CHECK(facing == 0);
        DOCTEST_CHECK(size_class == 0);
    }

    state.combat[2].facing_dir = 7;
    state.combat[2].size_class = 4;
    int16_t facing = -1;
    int16_t size_class = -1;
    BEAMS::Get_Beam_Target_Visuals(2, false, &facing, &size_class);
    DOCTEST_CHECK(facing == 7);
    DOCTEST_CHECK(size_class == 4);
}

DOCTEST_TEST_CASE("auto missile targeting uses the Pulsar's actual firing radius") {
    s_combat_state state;
    test::s_saved_value saved_radius{CMBTFIRE::spherical_range_to_missile.pulsar};
    CMBTFIRE::spherical_range_to_missile.pulsar = 30;
    state.Set_Target_Stack(3);

    auto& pulsar = TECHDATA::weapons[WEAPON_PULSAR];
    pulsar.type = WEAPON_TYPE_SPECIAL;
    pulsar.min_damage = pulsar.max_damage = 12;
    pulsar.natural_mods = 0;
    auto& nuclear_missile = TECHDATA::weapons[WEAPON_NUCLEAR_MISSILE];
    nuclear_missile.type = WEAPON_TYPE_MISSILE;
    nuclear_missile.min_damage = nuclear_missile.max_damage = 8;

    auto& source = state.combat[1];
    auto& weapon = source.weapons[0];
    weapon.weapon_id = WEAPON_PULSAR;
    weapon.active = 1;
    weapon.ammo = weapon.shots_left = weapon.count = 1;
    weapon.arc = WEAPON_FIRING_ARC_ALL_SECTORS;

    int16_t center_x, center_y;
    COMBINIT::Ship_Center_Offsets(1, &center_x, &center_y);
    auto& missile = state.missiles[3];
    missile.y = source.y * 20 + center_y;
    int32_t score = 0;

    missile.x = source.x * 20 + center_x + 30;
    DOCTEST_REQUIRE(CMBTAI::Range_To_Missile(1, 3) == 1);
    DOCTEST_CHECK(CMBTFIRE::Weapon_In_Range(0, 1, 3, TARGET_TYPE_MISSILE, 0) != 0);
    DOCTEST_CHECK(CMBTAI::Get_Current_Missile_Target(1, &score) == 3);
    DOCTEST_CHECK(score > 0);

    missile.x = source.x * 20 + center_x + 40;
    DOCTEST_REQUIRE(CMBTAI::Range_To_Missile(1, 3) == 1);
    DOCTEST_CHECK(CMBTFIRE::Weapon_In_Range(0, 1, 3, TARGET_TYPE_MISSILE, 0) == 0);
    DOCTEST_CHECK(CMBTAI::Get_Current_Missile_Target(1, &score) == -1);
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
    tracker->owner = game::owner_slot{1};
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

DOCTEST_TEST_CASE_FIXTURE(s_combat_state, "private final beam fire matches live interception before impact") {
    Set_Target_Stack(2);
    Set_Beam(0, 1);
    Set_Beam(1, 1);
    for (int i = 0; i < 2; ++i) combat[1].weapons[i].specials = WEAPON_MOD_FLAG_POINT_DEFENSE;
    combat[1].weapons[0].active = 0;
    combat[1].weapons[1].active = -1;
    combat[1].marine_count = 0xFF;
    TECHDATA::weapons[WEAPON_NUCLEAR_MISSILE].type = WEAPON_TYPE_MISSILE;
    TECHDATA::weapons[WEAPON_NUCLEAR_MISSILE].max_damage = 20;
    TECHDATA::weapons[WEAPON_NUCLEAR_MISSILE].natural_mods = 0;
    bool seeking = false;
    DOCTEST_SUBCASE("ordinary arrival leaves the disabled slot alone") {}
    DOCTEST_SUBCASE("seeking arrival enables both slots temporarily") { seeking = true; }

    auto world = std::make_unique<game::s_game_state>(game::current_state);
    auto arena = std::make_unique<game::s_combat_context>();
    std::array<s_combat_data, 3> units{combat[0], combat[1], combat[2]};
    auto flyers = missiles;
    arena->combat_data = units.data();
    arena->combat_total_ship_count = units.size();
    arena->missile = flyers.data();
    const CMBTMIS::s_unit_impact_effects effects{
        *+[](game::s_combat_context&, int16_t) { DOCTEST_FAIL("unexpected retarget"); }, nullptr,
        [](game::s_game_state& world, game::s_combat_context& combat, int16_t ship, int16_t flyer,
            const CMBTMIS::s_unit_impact_site& site) {
            const int16_t ordnance[15]{100, 100};
            const int16_t no_fighter_loadout[9]{};
            const auto retarget = +[](game::s_combat_context&, int16_t) { DOCTEST_FAIL("unexpected retarget"); };
            CMBTFIR2::Final_Beam_Fire(world, combat, ship, flyer, site.target_offset_x, site.target_offset_y,
                site.is_seeking, false, {ordnance, no_fighter_loadout, no_fighter_loadout}, *retarget);
        },
    };
    const int16_t ordnance[15]{100, 100};
    const auto impact = CMBTMIS::Resolve_Unit_Ordnance_Impact(*world, *arena, 3,
        ordnance, {210, 210, 10, 10, seeking}, {}, effects);
    DOCTEST_CHECK(impact.reached_volley == !seeking);
    DOCTEST_CHECK((units[1].armor_remaining == (seeking ? 1000 : 980)));
    DOCTEST_CHECK(units[1].weapons[0].active == 0);
    DOCTEST_CHECK(units[1].weapons[1].active == -1);
    DOCTEST_CHECK(units[1].weapons[0].shots_left == 0);
    DOCTEST_CHECK(units[1].weapons[1].shots_left == (seeking ? 0 : 1));
    DOCTEST_CHECK((flyers[3].type == WEAPON_NO_WEAPONS));
    DOCTEST_CHECK((missiles[3].quantity == 2));
    DOCTEST_CHECK(game_random::Get_Random_Seed() == 42);

    CMBTMIS::Resolve_Missile(3, 210, 210, seeking);
    DOCTEST_CHECK((combat[1].armor_remaining == units[1].armor_remaining));
    DOCTEST_CHECK(combat[1].weapons[0].active == units[1].weapons[0].active);
    DOCTEST_CHECK(combat[1].weapons[1].active == units[1].weapons[1].active);
    DOCTEST_CHECK(combat[1].weapons[1].shots_left == units[1].weapons[1].shots_left);
    DOCTEST_CHECK(game_random::Get_Random_Seed() == world->random_seed);
}

DOCTEST_TEST_CASE_FIXTURE(s_combat_state, "retiring a flyer retargets its pursuer using private fleet tech and geometry") {
    auto world = std::make_unique<game::s_game_state>(game::current_state);
    auto arena = std::make_unique<game::s_combat_context>();
    std::array<s_combat_data, 4> units{combat[0], combat[1], combat[2], combat[2]};
    std::vector<s_missile> flyers(MAX_COMBAT_FLYERS);
    arena->combat_data = units.data();
    arena->combat_total_ship_count = units.size();
    arena->missile = flyers.data();
    arena->attacking_faction = game::owner_slot{0};
    arena->defending_faction = game::owner_slot{1};
    units[3].x = 12;
    TECHDATA::weapons[WEAPON_NUCLEAR_MISSILE].type = WEAPON_TYPE_MISSILE;
    flyers[2].type = WEAPON_NUCLEAR_MISSILE;
    flyers[4].type = WEAPON_NUCLEAR_MISSILE;
    flyers[4].source_unit_idx = 1;
    flyers[4].target_unit_idx = 2;
    flyers[4].target_is_missile = 1;
    flyers[4].x = 210;
    flyers[4].y = 210;
    arena->incoming_valid[2] = true;
    arena->fighter_pursuit[4].valid = true;
    arena->fighter_pursuit[4].target_idx = 2;
    arena->fighter_pursuit[4].target_is_missile = true;
    missiles[2].type = WEAPON_NUCLEAR_MISSILE;

    bool guided = false;
    DOCTEST_SUBCASE("guidance chooses the closer enemy ship") {
        guided = true;
        world->players[0].tech_applications[TECH_APP_DAUNTLESS_GUIDANCE_SYSTEM] = TECH_RESEARCH_STATUS_RESEARCHED;
    }
    DOCTEST_SUBCASE("without guidance the pursuer retires too") {}

    CMBTMIS::Kill_Missile(*world, *arena, 2);
    DOCTEST_CHECK((flyers[2].type == WEAPON_NO_WEAPONS));
    DOCTEST_CHECK_FALSE(arena->incoming_valid[2]);
    DOCTEST_CHECK_FALSE(arena->fighter_pursuit[4].valid);
    DOCTEST_CHECK((flyers[4].type == (guided ? WEAPON_NUCLEAR_MISSILE : WEAPON_NO_WEAPONS)));
    if (guided) {
        DOCTEST_CHECK((flyers[4].target_unit_idx == 3));
        DOCTEST_CHECK(flyers[4].target_is_missile == 0);
    }
    DOCTEST_CHECK((missiles[2].type == WEAPON_NUCLEAR_MISSILE));
    DOCTEST_CHECK(game::current_state.players[0].tech_applications[TECH_APP_DAUNTLESS_GUIDANCE_SYSTEM] != TECH_RESEARCH_STATUS_RESEARCHED);
    DOCTEST_CHECK(game_random::Get_Random_Seed() == 42);
}

DOCTEST_TEST_CASE_FIXTURE(s_combat_state, "fighter reconsideration records failed chases in the supplied arena") {
    auto world = std::make_unique<game::s_game_state>(game::current_state);
    auto arena = std::make_unique<game::s_combat_context>();
    std::array<s_combat_data, 4> units{combat[0], combat[1], combat[2], combat[2]};
    std::vector<s_missile> flyers(MAX_COMBAT_FLYERS);
    arena->combat_data = units.data();
    arena->combat_total_ship_count = 3;
    arena->missile = flyers.data();
    arena->attacking_faction = game::owner_slot{0};
    arena->defending_faction = game::owner_slot{1};
    auto& fighter = flyers[4];
    fighter.type = WEAPON_INTERCEPTOR;
    fighter.source_unit_idx = 1;
    fighter.target_unit_idx = 2;
    fighter.speed = 27;
    fighter.x = fighter.y = 210;
    fighter.fighter_count = 2;
    TECHDATA::weapons[WEAPON_INTERCEPTOR].type = WEAPON_TYPE_FIGHTER;
    test::s_saved_value smarter{CMBTMIS::smarter_fighter_retargeting};
    test::s_saved_value fallback{CMBTMIS::fighter_pursuit_fallback};
    test::s_saved_value horizon{CMBTMIS::fighter_max_pursuit_turns};
    CMBTMIS::smarter_fighter_retargeting = true;
    CMBTMIS::fighter_pursuit_fallback = CMBTMIS::FIGHTER_PURSUIT_RETURN;
    CMBTMIS::fighter_max_pursuit_turns = 3;

    CMBTMIS::Reconsider_Fighter_Target(*world, *arena, 4);
    DOCTEST_REQUIRE((fighter.target_unit_idx == 2));
    for (int round = 1; round <= 2; ++round) {
        ++units[2].x;
        fighter.x += 20;
        arena->combat_turn = round;
        if (round == 2) arena->combat_total_ship_count = units.size();
        CMBTMIS::Reconsider_Fighter_Target(*world, *arena, 4);
        CMBTMIS::Reconsider_Fighter_Target(*world, *arena, 4);
        DOCTEST_CHECK(arena->failed_fighter_targets[4][0].failures == round);
    }
    DOCTEST_CHECK((fighter.target_unit_idx == 3));
    DOCTEST_CHECK(arena->fighter_pursuit[4].target_idx == 3);
    DOCTEST_CHECK((missiles[4].type == WEAPON_NO_WEAPONS));
    DOCTEST_CHECK(game_random::Get_Random_Seed() == 42);
}

DOCTEST_TEST_CASE_FIXTURE(s_combat_state, "fighter strikes and return match the live arrival rules in a private arena") {
    test::s_saved_array<int16_t, 9> beams{MOX::fighter_beam_type};
    test::s_saved_array<int16_t, 9> bombs{MOX::fighter_bomb_type};
    test::s_saved_value point_defense{CMBTFIRE::fighters_use_point_defense};
    test::s_saved_value offense{CMBTMIS::flyer_combat_modifier};
    CMBTFIRE::fighters_use_point_defense = 0;
    CMBTMIS::flyer_combat_modifier.fighters_offense_bonus = 500;
    Set_Target_Stack(4);
    auto& flyer = missiles[3];
    flyer.type = WEAPON_HEAVY_FIGHTER;
    flyer.fighter_count = 1;
    TECHDATA::weapons[WEAPON_HEAVY_FIGHTER].type = WEAPON_TYPE_FIGHTER;
    MOX::fighter_beam_type[1] = WEAPON_LASER_CANNON;
    MOX::fighter_bomb_type[1] = WEAPON_NUCLEAR_BOMB;
    TECHDATA::weapons[WEAPON_LASER_CANNON].min_damage = TECHDATA::weapons[WEAPON_LASER_CANNON].max_damage = 10;
    TECHDATA::weapons[WEAPON_NUCLEAR_BOMB].min_damage = TECHDATA::weapons[WEAPON_NUCLEAR_BOMB].max_damage = 15;
    TECHDATA::weapons[WEAPON_LASER_CANNON].natural_mods = TECHDATA::weapons[WEAPON_NUCLEAR_BOMB].natural_mods = 0;
    combat[1].tac_val_defense = -100;
    combat[1].marine_count = 0xFF;
    auto& bay = combat[2].weapons[0];
    bay.weapon_id = WEAPON_HEAVY_FIGHTER;
    combat[2].weapon_hits[0] = combat[2].weapon_hits_per_unit[0] = 2;

    bool intercept = false;
    DOCTEST_SUBCASE("heavy fighter fires beams and bombs before returning") {}
    DOCTEST_SUBCASE("heavy fighter strikes a flyer and does not bomb") {
        intercept = true;
        flyer.target_is_missile = 1;
        flyer.target_unit_idx = 4;
        missiles[4].type = WEAPON_NUCLEAR_MISSILE;
        missiles[4].source_unit_idx = 1;
        missiles[4].owner = game::owner_slot{0};
        missiles[4].quantity = 1;
    }
    test::s_saved_value hit_points{CMBTMIS::flyer_hit_points};
    CMBTMIS::flyer_hit_points.nuclear_missile = 1;
    auto world = std::make_unique<game::s_game_state>(game::current_state);
    auto arena = std::make_unique<game::s_combat_context>();
    std::array<s_combat_data, 3> units{combat[0], combat[1], combat[2]};
    auto flyers = missiles;
    arena->combat_data = units.data();
    arena->combat_total_ship_count = units.size();
    arena->missile = flyers.data();
    arena->attacking_faction = MOX::attacking_faction;
    arena->defending_faction = MOX::defending_faction;
    const CMBTAI::s_flyer_loadout loadout{MOX::ordnance_bonus, MOX::fighter_beam_type, MOX::fighter_bomb_type};
    const CMBTMIS::s_unit_impact_effects effects{*+[](game::s_combat_context&, int16_t) { DOCTEST_FAIL("unexpected landing retarget"); }};
    const auto impact = CMBTMIS::Resolve_Fighter_Impact(*world, *arena, 3, loadout, {210, 210, 10, 10}, {}, effects);
    DOCTEST_CHECK(impact.struck);
    DOCTEST_CHECK(impact.damage.absorbed == (intercept ? 1 : 100));
    DOCTEST_CHECK((units[1].armor_remaining == (intercept ? 1000 : 900)));
    DOCTEST_CHECK((flyers[3].target_unit_idx == 2));
    DOCTEST_CHECK(flyers[3].is_active == 1);
    DOCTEST_CHECK(game_random::Get_Random_Seed() == 42);
    DOCTEST_CHECK((combat[1].armor_remaining == 1000));

    CMBTMIS::Resolve_Missile(3, 210, 210);
    DOCTEST_CHECK((combat[1].armor_remaining == units[1].armor_remaining));
    DOCTEST_CHECK(std::memcmp(&flyers[3], &missiles[3], sizeof(s_missile)) == 0);
    DOCTEST_CHECK((flyers[4].type == missiles[4].type));
    DOCTEST_CHECK(world->random_seed == game_random::Get_Random_Seed());

    CMBTMIS::Resolve_Fighter_Impact(*world, *arena, 3, loadout, {350, 210, 10, 10}, {}, effects);
    CMBTMIS::Resolve_Missile(3, 350, 210);
    DOCTEST_CHECK((flyers[3].type == WEAPON_NO_WEAPONS && missiles[3].type == WEAPON_NO_WEAPONS));
    DOCTEST_CHECK(units[2].weapons[0].count == 1);
    DOCTEST_CHECK(bay.count == 1);
}

DOCTEST_TEST_CASE_FIXTURE(s_combat_state, "private destruction transfers crystal escorts and clears arena links before notifying") {
    auto world = std::make_unique<game::s_game_state>(game::current_state);
    auto arena = std::make_unique<game::s_combat_context>();
    std::array<s_combat_data, 4> units{combat[0], combat[1], combat[2], combat[2]};
    std::vector<s_missile> flyers(MAX_COMBAT_FLYERS);
    arena->combat_data = units.data();
    arena->combat_total_ship_count = units.size();
    arena->missile = flyers.data();
    arena->attacking_faction = game::owner_slot{0};
    arena->defending_faction = game::owner_slot{11};
    units[1].previous_owner = units[1].owner = game::owner_slot{11};
    units[1].is_retreating = 1;
    units[1].plasma_web_damage = 12;
    units[2].owner = game::owner_slot{11};
    units[2].stasis_source_idx = 1;
    units[3].x = 20;
    units[3].black_hole_source_idx = 2;
    units[3].black_hole_flag = 1;
    for (int i : {2, 3}) {
        flyers[i].type = WEAPON_NUCLEAR_MISSILE;
        flyers[i].target_unit_idx = 1;
        flyers[i].source_unit_idx = i == 2 ? 1 : 3;
    }
    int16_t ordnance[15]{100, 100};
    const CMBTFIRE::s_ship_destruction_effects effects{
        *+[](game::s_game_state&, game::s_combat_context&, int16_t, int16_t, int16_t) {
            DOCTEST_FAIL("ordinary destruction should not run a blast");
        },
        [](const game::s_combat_context& combat, int16_t ship, int16_t death, int16_t killer) {
            DOCTEST_CHECK(ship == 1);
            DOCTEST_CHECK(death == 1);
            DOCTEST_CHECK(killer == 3);
            DOCTEST_CHECK(combat.combat_data[1].unit_status == 5);
            DOCTEST_CHECK((combat.combat_data[2].stasis_source_idx == COMBAT_SHIP_NONE));
            DOCTEST_CHECK(combat.combat_data[2].owner == game::owner_slot{0});
            DOCTEST_CHECK_FALSE(combat.combat_data[3].black_hole_flag);
            DOCTEST_CHECK((combat.missile[2].type == WEAPON_NO_WEAPONS));
            DOCTEST_CHECK((combat.missile[3].type == WEAPON_NO_WEAPONS));
            DOCTEST_CHECK(combat.combat_grid[10][10] == -1);
            DOCTEST_CHECK(combat.combat_grid[17][10] == 2);
        },
    };
    DOCTEST_CHECK(CMBTFIRE::Destroy_Tactical_Ship(*world, *arena, 1, 1, 3, ordnance, effects));
    DOCTEST_CHECK_FALSE(CMBTFIRE::Destroy_Tactical_Ship(*world, *arena, 1, 1, 3, ordnance, effects));
    DOCTEST_CHECK(units[1].is_retreating == 0);
    DOCTEST_CHECK((units[1].plasma_web_damage == 0));
    DOCTEST_CHECK(combat[1].unit_status == 0);
    DOCTEST_CHECK(combat[2].owner == game::owner_slot{1});
}

DOCTEST_TEST_CASE_FIXTURE(s_combat_state, "private blast runs before source removal and guards reentrant destruction") {
    auto world = std::make_unique<game::s_game_state>(game::current_state);
    auto arena = std::make_unique<game::s_combat_context>();
    std::array<s_combat_data, 3> units{combat[0], combat[1], combat[2]};
    std::vector<s_missile> flyers(MAX_COMBAT_FLYERS);
    arena->combat_data = units.data();
    arena->combat_total_ship_count = units.size();
    arena->missile = flyers.data();
    units[1].combat_status_flags = 1;
    units[2].stasis_source_idx = 1;
    int16_t ordnance[15]{100, 100};
    const CMBTFIRE::s_ship_destruction_effects effects{
        *+[](game::s_game_state& world, game::s_combat_context& combat, int16_t ship, int16_t type, int16_t damage) {
            DOCTEST_CHECK(ship == 1);
            DOCTEST_CHECK(type == 3);
            DOCTEST_CHECK(damage == CMBTFIR2::Damage_From_Ship_Exploding(combat.combat_data[1]));
            DOCTEST_CHECK(combat.combat_data[1].unit_status == 0);
            DOCTEST_CHECK((combat.combat_data[2].stasis_source_idx == COMBAT_SHIP_NONE));
            int16_t ordnance[15]{100, 100};
            const CMBTFIRE::s_ship_destruction_effects nested{
                *+[](game::s_game_state&, game::s_combat_context&, int16_t, int16_t, int16_t) {
                    DOCTEST_FAIL("unexpected nested blast");
                }, [](const game::s_combat_context& combat, int16_t ship, int16_t, int16_t) {
                    DOCTEST_CHECK(ship == 2);
                    DOCTEST_CHECK(combat.combat_data[1].unit_status == 0);
                },
            };
            DOCTEST_CHECK_FALSE(CMBTFIRE::Destroy_Tactical_Ship(world, combat, 1, 3, 2, ordnance, nested));
            DOCTEST_CHECK(CMBTFIRE::Destroy_Tactical_Ship(world, combat, 2, 1, 1, ordnance, nested));
        }, [](const game::s_combat_context& combat, int16_t ship, int16_t, int16_t) {
            DOCTEST_CHECK(ship == 1);
            DOCTEST_CHECK(combat.combat_data[1].unit_status == 5);
            DOCTEST_CHECK(combat.combat_data[2].unit_status == 5);
        },
    };
    DOCTEST_CHECK(CMBTFIRE::Destroy_Tactical_Ship(*world, *arena, 1, 3, 2, ordnance, effects));
    DOCTEST_CHECK(units[1].combat_status_flags == 1);
    DOCTEST_CHECK(units[2].combat_status_flags == 0);
    DOCTEST_CHECK(combat[1].unit_status == 0);
    DOCTEST_CHECK(game_random::Get_Random_Seed() == 42);
}

DOCTEST_TEST_CASE("returning flyers land and retire in their own arena") {
    auto arena = std::make_unique<game::s_combat_context>();
    std::array<s_combat_data, 2> units{};
    std::vector<s_missile> flyers(MAX_COMBAT_FLYERS);
    arena->combat_data = units.data();
    arena->combat_total_ship_count = units.size();
    arena->missile = flyers.data();
    auto& bay = units[1].weapons[0];
    bay.weapon_id = WEAPON_INTERCEPTOR;
    units[1].weapon_hits[0] = 8;
    units[1].weapon_hits_per_unit[0] = 2;
    flyers[2].type = WEAPON_INTERCEPTOR;
    flyers[2].quantity = 12;
    flyers[2].source_unit_idx = flyers[2].target_unit_idx = 1;
    flyers[2].is_active = 1;
    flyers[5].target_is_missile = 1;
    flyers[5].target_unit_idx = 2;
    arena->incoming_valid[2] = true;
    arena->fighter_pursuit[5].valid = true;
    arena->fighter_pursuit[5].target_is_missile = true;
    arena->fighter_pursuit[5].target_idx = 2;
    const auto retarget = +[](game::s_combat_context& combat, int16_t i) {
        DOCTEST_CHECK(i == 5);
        DOCTEST_CHECK((combat.missile[2].type == 0));
        DOCTEST_CHECK_FALSE(combat.fighter_pursuit[i].valid);
        combat.missile[i].target_unit_idx = 1;
    };
    const auto live_flyers = game::current_combat.missile;
    DOCTEST_REQUIRE(CMBTMIS::Try_Land_Returning_Flyer(*arena, 2, *retarget));
    DOCTEST_CHECK(bay.count == 3);
    DOCTEST_CHECK(bay.ammo == 1);
    DOCTEST_CHECK_FALSE(arena->incoming_valid[2]);
    DOCTEST_CHECK((flyers[5].target_unit_idx == 1));
    DOCTEST_CHECK(game::current_combat.missile == live_flyers);
}

DOCTEST_TEST_CASE("ordnance volley draws from the supplied world and dispatches all envelope arcs in order") {
    auto world = std::make_unique<game::s_game_state>();
    world->random_seed = 145;
    auto expected = std::make_unique<game::s_game_state>(*world);
    test::s_saved_value saved_defense{CMBTMIS::missile_defense};
    CMBTMIS::missile_defense.displacement_device_missiles_miss_percent = 0;
    CMBTMIS::missile_defense.cloaking_device_missile_defense = 0;
    CMBTMIS::missile_defense.cloaking_device_missile_miss_percent = 0;
    auto arena = std::make_unique<game::s_combat_context>();
    std::array<s_combat_data, 2> units{};
    std::array<s_missile, 1> flyers{};
    arena->combat_data = units.data();
    arena->missile = flyers.data();
    flyers[0].quantity = 2;
    units[1].special_status_flag = 1;
    struct_::Set_Bit_Field(units[1].special_device_flags, SPECIAL_DISPLACEMENT_DEVICE);
    const CMBTMIS::s_ordnance_impact_effects effects{
        *+[](const game::s_combat_context&, int16_t) { return true; },
        *+[](game::s_game_state&, game::s_combat_context& combat, const CMBTMIS::s_ordnance_impact& hit,
            int16_t arc, int16_t& absorbed, int16_t& internal) {
            DOCTEST_CHECK(arc == combat.cur_ship);
            DOCTEST_CHECK(hit.target == 1);
            DOCTEST_CHECK(absorbed == 12);
            ++combat.cur_ship;
            internal = 3;
            combat.missile[0].quantity = 0; // Finish this hit, but don't roll for a second missile.
        },
    };
    const auto live_seed = game_random::Get_Random_Seed();
    for (int i = 0; i < 3; ++i) game_random::Random(*expected, 100);
    const auto result = CMBTMIS::Resolve_Ordnance_Volley(*world, *arena, 0,
        {1, 2, 12, 0, WEAPON_MOD_FLAG_ENVELOPING, 0}, effects);
    DOCTEST_CHECK(world->random_seed == expected->random_seed);
    DOCTEST_CHECK(game_random::Get_Random_Seed() == live_seed);
    DOCTEST_CHECK((arena->cur_ship == 4 && result.absorbed == 48 && result.internal == 12));
}

DOCTEST_TEST_CASE_FIXTURE(s_combat_state, "live and supplied ordnance damage consume the same shield, armor and RNG") {
    auto world = std::make_unique<game::s_game_state>(game::current_state);
    auto arena = std::make_unique<game::s_combat_context>();
    auto& target = combat[2];
    target.shield_type = 1;
    target.shield_current_hits = 10;
    target.shield_arc_current[2] = 5;
    target.marine_count = 8;
    test::s_saved_value shield_class{TECHDATA::shields[1].shield_class};
    TECHDATA::shields[1].shield_class = 2;
    test::s_saved_value nebula{MOX::in_nebula_flag};
    MOX::in_nebula_flag = 0;
    std::array<s_combat_data, 3> units{combat[0], combat[1], target};
    arena->combat_data = units.data();
    arena->combat_total_ship_count = units.size();
    std::array<s_missile, 1> flyers{};
    flyers[0].quantity = 1;
    arena->missile = flyers.data();
    const CMBTMIS::s_ordnance_impact_effects effects{
        *+[](const game::s_combat_context&, int16_t) { return false; },
        *+[](game::s_game_state& state, game::s_combat_context& context, const CMBTMIS::s_ordnance_impact& hit,
            int16_t arc, int16_t& damage, int16_t& shield) {
            CMBTFIRE::Apply_Unit_Damage(state, context, hit.target, &damage, &shield, arc,
                hit.specials, hit.weapon_flags, 0, 0, 0, {});
        },
    };
    const auto seed = game_random::Get_Random_Seed();
    const auto expected_seed = Seed_After_Rolls(2); // Hit and internal selection; armor absorbs the rest.
    const auto hit = CMBTMIS::Resolve_Ordnance_Volley(*world, *arena, 0, {2, 2, 14, 0, 0, 0}, effects);
    DOCTEST_CHECK((target.armor_remaining == 1000));
    DOCTEST_CHECK((target.shield_arc_current[2] == 5));
    DOCTEST_CHECK(game_random::Get_Random_Seed() == seed);
    DOCTEST_CHECK(world->random_seed == expected_seed);
    DOCTEST_CHECK((units[2].armor_remaining == 993));
    DOCTEST_CHECK((units[2].shield_arc_current[2] == 0));

    game_random::Random(100); // The live adapter receives an already successful hit.
    int16_t damage = 14;
    int16_t shield = 0;
    DOCTEST_CHECK(CMBTFIRE::Apply_Ship_Damage(2, &damage, &shield, 2, 0, 0, 0, 0, 0) == 3);
    DOCTEST_CHECK((damage == hit.absorbed && shield == hit.internal));
    DOCTEST_CHECK((target.armor_remaining == units[2].armor_remaining));
    DOCTEST_CHECK(target.marine_count == units[2].marine_count);
    DOCTEST_CHECK(game_random::Get_Random_Seed() == world->random_seed);

    const auto live_seed = game_random::Get_Random_Seed();
    const auto expected_after_drive_hit = Seed_After_Rolls(4); // Selection, then three casualty rolls.
    units[2].shield_type = 0;
    damage = 3;
    DOCTEST_CHECK(CMBTFIRE::Apply_Unit_Damage(*world, *arena, 2, &damage, &shield, 2,
        0, 0, 0, 1, 1, {}) == 2);
    DOCTEST_CHECK((units[2].drive_current_hits == 7));
    DOCTEST_CHECK((units[2].armor_remaining == 993));
    DOCTEST_CHECK((target.drive_current_hits == 10));
    DOCTEST_CHECK(world->random_seed == expected_after_drive_hit);
    DOCTEST_CHECK(game_random::Get_Random_Seed() == live_seed);
}

DOCTEST_TEST_CASE_FIXTURE(s_combat_state, "supplied subsystem hits release the first matching continuing effect") {
    auto world = std::make_unique<game::s_game_state>(game::current_state);
    auto arena = std::make_unique<game::s_combat_context>();
    std::array<s_combat_data, 4> units{combat[0], combat[1], combat[2], combat[3]};
    arena->combat_data = units.data();
    arena->combat_total_ship_count = units.size();
    auto& source = units[1];
    source.weapon_hits[0] = source.weapon_hits_per_unit[0] = 3;
    source.weapons[0].weapon_id = 0x25; // Black Hole Generator
    source.weapons[0].count = 1;
    for (int i : {2, 3}) {
        units[i].black_hole_source_idx = 1;
        units[i].black_hole_flag = 1;
    }
    int16_t damage = 4;
    CMBTFIR2::Apply_Internal_Damage(*world, *arena, 1, &damage, 3, 0, 0, {});
    DOCTEST_CHECK(damage == 1);
    DOCTEST_CHECK((source.weapon_hits[0] == 0));
    DOCTEST_CHECK((units[2].black_hole_source_idx == COMBAT_SHIP_NONE));
    DOCTEST_CHECK((units[3].black_hole_source_idx == 1));
    DOCTEST_CHECK((combat[2].black_hole_source_idx == COMBAT_SHIP_NONE));
}

DOCTEST_TEST_CASE_FIXTURE(s_combat_state, "continuing effect refresh uses private officers, jammers and ordnance") {
    auto world = std::make_unique<game::s_game_state>(game::current_state);
    auto arena = std::make_unique<game::s_combat_context>();
    std::array<s_combat_data, 3> units{combat[0], combat[1], combat[2]};
    arena->combat_data = units.data();
    arena->combat_total_ship_count = units.size();
    arena->attacking_faction = game::owner_slot{0};
    arena->defending_faction = game::owner_slot{1};

    test::s_saved_value interactive{COMBAT1::interactive_combat_stats};
    test::s_saved_value defense{CMBTMIS::missile_defense};
    COMBAT1::interactive_combat_stats = 1;
    CMBTMIS::missile_defense.ecm_jammer_missile_defense = 30;
    CMBTMIS::missile_defense.wide_area_jammer_fleet_missile_defense = 70;
    world->players[0].traits[TRAIT_SHIP_ATTACK] = 17;
    world->players[0].traits[TRAIT_SHIP_DEFENSE] = 13;
    units[1].ship_id = game::id_ship{100};
    units[2].owner = units[1].owner;
    units[2].ship_id = game::id_ship{101};
    constexpr game::id_leader captain{0};
    units[2].officer_id = captain;
    auto& officer = world->leaders.at(captain.id);
    officer.id = captain;
    officer.employer = game::id_player{0};
    officer.special_skills = LEADER_SHIP_SKILL_ORDNANCE | LEADER_SHIP_SKILL_HELMSMAN | LEADER_SHIP_SKILL_WEAPONRY;
    struct_::Set_Bit_Field(units[1].special_device_flags, SPECIAL_ECM_JAMMER);
    struct_::Set_Bit_Field(units[2].special_device_flags, SPECIAL_WIDE_AREA_JAMMER);
    units[2].stasis_source_idx = 1;
    int16_t ordnance[15]{};
    ordnance[2] = 731;

    COMBAT1::Refresh_After_Continuing_Effect_Removal(*world, *arena, ordnance);
    const int16_t prior_evade = units[1].tac_val_evade;
    const int16_t prior_attack = units[1].tac_val_attack;
    DOCTEST_CHECK(prior_attack == 17 + MOX::crew_data[units[1].crew_quality].attack + CMBTFIR2::Weaponry_Bonus(*world, captain));
    DOCTEST_CHECK(prior_evade == 13 + MOX::crew_data[units[1].crew_quality].defense / 2 +
        CMBTFIR2::Helmsman_Bonus(*world, captain) / 2 + 30);
    DOCTEST_CHECK(ordnance[0] == 100 + CMBTFIR2::Leader_Ordnance_Bonus(*world, captain));
    DOCTEST_CHECK(ordnance[1] == 100);
    DOCTEST_CHECK(ordnance[2] == 731);

    COMBAT1::Clear_Continuing_Effect_Links(*arena, 1);
    COMBAT1::Refresh_After_Continuing_Effect_Removal(*world, *arena, ordnance);
    DOCTEST_CHECK((units[1].tac_val_evade == prior_evade + 40));
    DOCTEST_CHECK((units[1].tac_val_attack == prior_attack));
    units[2].is_captured = 1;
    COMBAT1::Refresh_After_Continuing_Effect_Removal(*world, *arena, ordnance);
    DOCTEST_CHECK((units[1].tac_val_attack == prior_attack - CMBTFIR2::Weaponry_Bonus(*world, captain)));
    DOCTEST_CHECK(ordnance[0] == 100);
    DOCTEST_CHECK(MOX::ordnance_bonus[0] == 100);
    DOCTEST_CHECK((combat[1].tac_val_attack == 0));
    DOCTEST_CHECK(game::current_state.players[0].traits[TRAIT_SHIP_ATTACK] == 0);
}

DOCTEST_TEST_CASE_FIXTURE(s_combat_state, "internal computer damage recomputes private tactical ratings") {
    auto world = std::make_unique<game::s_game_state>(game::current_state);
    auto arena = std::make_unique<game::s_combat_context>();
    std::array<s_combat_data, 3> units{combat[0], combat[1], combat[2]};
    arena->combat_data = units.data();
    arena->combat_total_ship_count = units.size();
    auto& unit = units[1];
    unit.computer_current_hits = 2;
    unit.computer_type = 1;
    unit.ship_id = game::id_ship{100};
    test::s_saved_value interactive{COMBAT1::interactive_combat_stats};
    test::s_saved_value computer{TECHDATA::computers[1]};
    COMBAT1::interactive_combat_stats = 1;
    TECHDATA::computers[1].bonus = 22;
    world->players[0].traits[TRAIT_SHIP_ATTACK] = 9;

    COMBAT1::Recalculate_Combat_Ship(*world, *arena, 1);
    const int16_t prior_attack = unit.tac_val_attack;
    const int16_t prior_defense = unit.tac_val_defense;
    DOCTEST_CHECK(prior_attack == 31 + MOX::crew_data[unit.crew_quality].attack);
    int16_t damage = 2;
    CMBTFIR2::Apply_Internal_Damage(*world, *arena, 1, &damage, 8, 0, 0, {});
    DOCTEST_CHECK(damage == 0);
    DOCTEST_CHECK((unit.computer_current_hits == 0));
    DOCTEST_CHECK((unit.tac_val_attack == prior_attack - 22));
    DOCTEST_CHECK((unit.tac_val_defense == prior_defense));
    DOCTEST_CHECK((combat[1].tac_val_attack == 0));
}

DOCTEST_TEST_CASE("defensive fire dispatch filters weapons and stops after the target dies") {
    auto world = std::make_unique<game::s_game_state>();
    world->random_seed = 146;
    auto expected = std::make_unique<game::s_game_state>(*world);
    auto arena = std::make_unique<game::s_combat_context>();
    std::array<s_combat_data, 4> units{};
    arena->combat_data = units.data();
    arena->combat_total_ship_count = units.size();
    test::s_saved_value saved_fire{CMBTFIR2::defensive_fire};
    test::s_saved_value saved_laser{TECHDATA::weapons[WEAPON_LASER_CANNON]};
    TECHDATA::weapons[WEAPON_LASER_CANNON].type = WEAPON_TYPE_BEAM;
    CMBTFIR2::defensive_fire.alternate_enabled = 1;
    CMBTFIR2::defensive_fire.alternate_chance[0] = 100;
    CMBTFIR2::defensive_fire.maximum_range = 1;
    for (int i : {2, 3}) {
        auto& unit = units[i];
        unit.owner = game::owner_slot{1};
        unit.stasis_source_idx = COMBAT_SHIP_NONE;
        unit.ai_range_tactic = 4;
        unit.weapons[0].weapon_id = WEAPON_LASER_CANNON;
        unit.weapons[0].active = 0;
        unit.weapons[1].weapon_id = WEAPON_LASER_CANNON;
        for (int slot = 1; slot < 8; ++slot) unit.weapons[slot].active = -1;
    }
    const CMBTFIR2::s_defensive_fire_effects effects{
        *+[](const game::s_combat_context& combat, int16_t target) { return combat.combat_data[target].unit_status == 5; },
        *+[](const game::s_combat_context&, int16_t, int16_t, int16_t, int16_t) -> int16_t { return 1; },
        *+[](const game::s_game_state&, const game::s_combat_context&, int16_t, int16_t slot, int16_t, int16_t) -> int16_t {
            DOCTEST_CHECK(slot == 0);
            return 10;
        },
        *+[](game::s_game_state&, game::s_combat_context& combat, int16_t attacker, int16_t target, int16_t, int16_t) {
            DOCTEST_CHECK(attacker == 2);
            DOCTEST_CHECK(combat.combat_data[attacker].weapons[0].active == 1);
            DOCTEST_CHECK(combat.combat_data[attacker].weapons[1].active == -1);
            combat.combat_data[target].unit_status = 5;
        },
    };
    game_random::Random(*expected, 100);
    const auto live_seed = game_random::Get_Random_Seed();
    CMBTFIR2::Defensive_Fire_Check(*world, *arena, false, 1, 0, 0, effects);
    DOCTEST_CHECK(units[1].unit_status == 5);
    DOCTEST_CHECK(units[2].weapons[0].active == 0);
    DOCTEST_CHECK(units[2].weapons[1].active == -1);
    DOCTEST_CHECK(world->random_seed == expected->random_seed);
    DOCTEST_CHECK(game_random::Get_Random_Seed() == live_seed);
}

DOCTEST_TEST_CASE("beam FX lookup handles a full reflected volley without a spare terminator") {
    s_beam_fx_entry volley[16] = {};
    for (int16_t slot = 0; slot < 8; ++slot) {
        volley[slot * 2].weapon_id = WEAPON_LASER_CANNON;
        volley[slot * 2].shot_count = 1;
        volley[slot * 2 + 1] = volley[slot * 2];
        volley[slot * 2 + 1].is_damage_entry = 1;
    }

    for (int16_t index = 0; index < 16; ++index) {
        const s_beam_fx_entry* entry = BEAMS::Get_Beam_FX_Entry(volley, index);
        DOCTEST_REQUIRE(entry == &volley[index]);
        DOCTEST_CHECK((entry->weapon_id == WEAPON_LASER_CANNON));
        DOCTEST_CHECK((entry->is_damage_entry == index % 2));
    }

    DOCTEST_CHECK(BEAMS::Get_Beam_FX_Entry(volley, 16) == nullptr);
    DOCTEST_CHECK(BEAMS::Get_Beam_FX_Entry(volley, -1) == nullptr);
    DOCTEST_CHECK(BEAMS::Get_Beam_FX_Entry(volley, -1000) == nullptr);
    DOCTEST_CHECK(BEAMS::Get_Beam_FX_Entry(nullptr, 0) == nullptr);
}

DOCTEST_TEST_CASE("beam FX waiting slots advance reflections without indexing the waiting marker") {
    s_beam_fx_entry volley[16] = {};
    for (auto& entry : volley) {
        entry.weapon_id = WEAPON_LASER_CANNON;
    }

    DOCTEST_CHECK(BEAMS::Can_Advance_Beam_FX_Slot(volley, -1000, 0));
    DOCTEST_CHECK_FALSE(BEAMS::Can_Advance_Beam_FX_Slot(volley, -1, 20));
    DOCTEST_CHECK_FALSE(BEAMS::Can_Advance_Beam_FX_Slot(volley, 16, 20));
    DOCTEST_CHECK_FALSE(BEAMS::Can_Advance_Beam_FX_Slot(volley, 15, 8));
    DOCTEST_CHECK(BEAMS::Can_Advance_Beam_FX_Slot(volley, 15, 9));

    volley[15].weapon_id = WEAPON_NO_WEAPONS;
    DOCTEST_CHECK(BEAMS::Can_Advance_Beam_FX_Slot(volley, 15, 0));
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
        const int32_t speed = CMBTMIS::Missile_Speed(WEAPON_MERCULITE_MISSILE, 0, game::owner_slot{0});

        CMBTMIS::Fire_Missile(1, 2, 0, 0);

        DOCTEST_CHECK((state.missiles[0].type == WEAPON_MERCULITE_MISSILE));
        DOCTEST_CHECK((state.missiles[0].quantity == 2));
        DOCTEST_CHECK((state.missiles[0].x == 246));
        DOCTEST_CHECK((state.missiles[0].travel_dist == speed * 20 - 36));
        DOCTEST_CHECK(game_random::Get_Random_Seed() == 42);
    }
}

DOCTEST_TEST_CASE_FIXTURE(s_combat_state, "private mixed firing matches live launch, merge and ammo spending") {
    Set_Beam(0, 1);
    for (int slot = 1; slot <= 4; ++slot) {
        auto& weapon = combat[1].weapons[slot];
        weapon.active = 1;
        weapon.arc = WEAPON_FIRING_ARC_ALL_SECTORS;
        weapon.count = weapon.shots_left = 2;
        weapon.ammo = 2;
        weapon.weapon_id = slot == 1 ? WEAPON_MERCULITE_MISSILE
            : slot == 2 ? WEAPON_ANTI_MATTER_TORP : WEAPON_HEAVY_FIGHTER;
    }
    TECHDATA::weapons[WEAPON_MERCULITE_MISSILE].type = WEAPON_TYPE_MISSILE;
    TECHDATA::weapons[WEAPON_ANTI_MATTER_TORP].type = WEAPON_TYPE_TORPEDO;
    TECHDATA::weapons[WEAPON_ANTI_MATTER_TORP].ammo = 3;
    TECHDATA::weapons[WEAPON_HEAVY_FIGHTER].type = WEAPON_TYPE_FIGHTER;
    combat[1].weapons[2].ammo = 0;

    test::s_saved_value limit{COMBINIT::max_flyers_total};
    test::s_saved_value side_limit{COMBINIT::max_flyers_per_side};
    COMBINIT::max_flyers_total = 20;
    COMBINIT::max_flyers_per_side = 20;
    bool at_capacity = false;
    DOCTEST_SUBCASE("compatible sorties merge after opening flight") {}
    DOCTEST_SUBCASE("failed allocations still spend the attempted shots") {
        COMBINIT::max_flyers_total = 1;
        at_capacity = true;
    }

    auto world = std::make_unique<game::s_game_state>(game::current_state);
    auto arena = std::make_unique<game::s_combat_context>();
    std::array<s_combat_data, 3> units{combat[0], combat[1], combat[2]};
    std::vector<s_missile> flyers(MAX_COMBAT_FLYERS);
    arena->combat_data = units.data();
    arena->combat_total_ship_count = units.size();
    arena->missile = flyers.data();
    arena->incoming_valid[0] = true;
    arena->fighter_pursuit[0].valid = true;
    const CMBTMIS::s_tactical_launch launch{{210, 210, 350, 210}, false,
        {*+[](game::s_game_state&, game::s_combat_context&, int16_t, int16_t, int16_t) {
            DOCTEST_FAIL("distant launch resolved an impact");
        }, *+[](game::s_combat_context&, int16_t) { DOCTEST_FAIL("unexpected range expiration"); }},
        *+[](game::s_combat_context&, int16_t) { DOCTEST_FAIL("unexpected retarget"); }};
    const auto bearing = CMBTDRW1::Relative_Bearing(1, 2);
    const CMBTFIRE::s_unit_beam_geometry geometry{CMBTAI::Range_To_Ship(1, 2),
        CMBTFIRE::Facing_Shield(CMBTDRW1::Relative_Bearing(2, 1)), CMBTFIRE::Facing_Shield(bearing)};
    const auto action = CMBTFIRE::Fire_Unit_Weapons(*world, *arena, 1, 2, CMBTDRW1::Get_Weapon_Arc(bearing),
        geometry, MOX::ordnance_bonus, {}, launch);
    DOCTEST_CHECK(action.shots_fired == 5);
    DOCTEST_CHECK((flyers[0].type == WEAPON_MERCULITE_MISSILE && flyers[0].x == 246));
    DOCTEST_CHECK_FALSE(arena->incoming_valid[0]);
    DOCTEST_CHECK_FALSE(arena->fighter_pursuit[0].valid);
    DOCTEST_CHECK((flyers[1].type == (at_capacity ? WEAPON_NO_WEAPONS : WEAPON_ANTI_MATTER_TORP)));
    DOCTEST_CHECK((flyers[2].quantity == (at_capacity ? 0 : 16)));
    DOCTEST_CHECK((flyers[3].type == WEAPON_NO_WEAPONS));
    DOCTEST_CHECK(units[1].weapons[2].ammo == 3);
    DOCTEST_CHECK((missiles[0].type == WEAPON_NO_WEAPONS));
    DOCTEST_CHECK(game_random::Get_Random_Seed() == 42);

    CMBTFIRE::Fire_Ship(1, 200, 200, 2, 340, 200, TARGET_TYPE_SHIP);
    DOCTEST_CHECK(std::memcmp(flyers.data(), missiles.data(), sizeof(s_missile) * flyers.size()) == 0);
    for (int slot = 0; slot <= 4; ++slot) {
        DOCTEST_CHECK(units[1].weapons[slot].shots_left == 0);
        DOCTEST_CHECK(units[1].weapons[slot].ammo == combat[1].weapons[slot].ammo);
        DOCTEST_CHECK(combat[1].weapons[slot].shots_left == 0);
    }
    DOCTEST_CHECK((units[2].armor_remaining == combat[2].armor_remaining));
    DOCTEST_CHECK(world->random_seed == game_random::Get_Random_Seed());
}

DOCTEST_TEST_CASE_FIXTURE(s_combat_state, "private missile launch resolves a real impact like live firing") {
    auto& weapon = combat[1].weapons[0];
    weapon.weapon_id = WEAPON_MERCULITE_MISSILE;
    weapon.arc = WEAPON_FIRING_ARC_ALL_SECTORS;
    weapon.active = weapon.ammo = weapon.shots_left = weapon.count = 1;
    weapon.specials = WEAPON_MOD_FLAG_MIRV;
    TECHDATA::weapons[weapon.weapon_id].type = WEAPON_TYPE_MISSILE;
    TECHDATA::weapons[weapon.weapon_id].natural_mods = 0;
    TECHDATA::weapons[weapon.weapon_id].max_damage = 10;
    auto& target = combat[2];
    target.x = 11;
    target.marine_count = 0xFF;
    auto world = std::make_unique<game::s_game_state>(game::current_state);
    auto arena = std::make_unique<game::s_combat_context>();
    std::array<s_combat_data, 3> units{combat[0], combat[1], target};
    std::vector<s_missile> flyers(MAX_COMBAT_FLYERS);
    arena->combat_data = units.data();
    arena->combat_total_ship_count = units.size();
    arena->missile = flyers.data();
    const CMBTMIS::s_tactical_launch launch{{210, 210, 230, 210}, false,
        {*+[](game::s_game_state& world, game::s_combat_context& arena, int16_t flyer, int16_t x, int16_t y) {
            const auto retarget = +[](game::s_combat_context&, int16_t) { DOCTEST_FAIL("unexpected retarget"); };
            const auto result = CMBTMIS::Resolve_Unit_Ordnance_Impact(world, arena, flyer,
                MOX::ordnance_bonus, {x, y, 10, 10}, {}, {*retarget});
            DOCTEST_CHECK(result.reached_volley);
            DOCTEST_CHECK(result.damage.absorbed == 40);
            DOCTEST_CHECK(result.death_type == 0);
        }, *+[](game::s_combat_context&, int16_t) { DOCTEST_FAIL("unexpected range expiration"); }},
        *+[](game::s_combat_context&, int16_t) { DOCTEST_FAIL("unexpected retarget"); }};
    const auto result = CMBTFIRE::Fire_Unit_Weapons(*world, *arena, 1, 2, WEAPON_FIRING_ARC_ALL_SECTORS,
        {1, 0, 0}, MOX::ordnance_bonus, {}, launch);
    DOCTEST_CHECK(result.shots_fired == 1);
    DOCTEST_CHECK((units[2].armor_remaining == 960));
    DOCTEST_CHECK((flyers[0].type == WEAPON_NO_WEAPONS));
    DOCTEST_CHECK_FALSE(arena->incoming_valid[0]);
    DOCTEST_CHECK((target.armor_remaining == 1000));
    DOCTEST_CHECK(game_random::Get_Random_Seed() == 42);
    DOCTEST_CHECK(world->random_seed == Seed_After_Rolls(8));

    CMBTFIRE::Fire_Ship(1, 200, 200, 2, 220, 200, TARGET_TYPE_SHIP);
    DOCTEST_CHECK((target.armor_remaining == units[2].armor_remaining));
    DOCTEST_CHECK((missiles[0].type == WEAPON_NO_WEAPONS));
    DOCTEST_CHECK(game_random::Get_Random_Seed() == world->random_seed);
}

DOCTEST_TEST_CASE_FIXTURE(s_combat_state, "private ordnance runs lightning before final fire and retires an empty stack") {
    test::s_saved_value ratio{CMBTMIS::lightning_field_ratio};
    test::s_saved_value mode{CMBTMIS::lightning_field_mode};
    CMBTMIS::lightning_field_ratio = 100;
    CMBTMIS::lightning_field_mode = CMBTMIS::LIGHTNING_FIELD_MODE_UNIFORM;
    auto world = std::make_unique<game::s_game_state>(game::current_state);
    auto arena = std::make_unique<game::s_combat_context>();
    std::array<s_combat_data, 3> units{combat[0], combat[1], combat[2]};
    std::vector<s_missile> flyers(MAX_COMBAT_FLYERS);
    arena->combat_data = units.data();
    arena->combat_total_ship_count = units.size();
    arena->missile = flyers.data();
    flyers[0].type = WEAPON_MERCULITE_MISSILE;
    flyers[0].source_unit_idx = 1;
    flyers[0].target_unit_idx = 2;
    flyers[0].is_active = 1;
    flyers[0].quantity = 2;
    flyers[0].x = 325;
    flyers[0].y = 210;
    TECHDATA::weapons[WEAPON_MERCULITE_MISSILE].type = WEAPON_TYPE_MISSILE;
    struct_::Set_Bit_Field(units[2].special_device_flags, SPECIAL_LIGHTNING_FIELD);
    const CMBTMIS::s_unit_impact_effects effects{
        *+[](game::s_combat_context&, int16_t) { DOCTEST_FAIL("unexpected retarget"); }, nullptr,
        [](game::s_game_state&, game::s_combat_context& arena, int16_t target, int16_t flyer,
            const CMBTMIS::s_unit_impact_site& site) {
            DOCTEST_CHECK(target == 2);
            DOCTEST_CHECK((arena.missile[flyer].quantity == 0));
            DOCTEST_CHECK(site.is_seeking);
            ++arena.combat_turn;
        },
    };
    const auto result = CMBTMIS::Resolve_Unit_Ordnance_Impact(*world, *arena, 0, MOX::ordnance_bonus,
        {350, 210, 10, 10, true}, {}, effects);
    DOCTEST_CHECK_FALSE(result.reached_volley);
    DOCTEST_CHECK(arena->combat_turn == 1);
    DOCTEST_CHECK((flyers[0].type == WEAPON_NO_WEAPONS));
    DOCTEST_CHECK((units[2].armor_remaining == 1000));
    DOCTEST_CHECK(world->random_seed == Seed_After_Rolls(2));
    DOCTEST_CHECK(game_random::Get_Random_Seed() == 42);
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

    COMBINIT::Plasma_Web_Damage(game::owner_slot{1});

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
