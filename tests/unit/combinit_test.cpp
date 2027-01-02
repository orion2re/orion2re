#include "pch.h"
#include "../fixtures/ship_rows.h"

#include "doctest/doctest.h"
#include "game/combinit.h"

namespace TEST_COMBINIT {
    void Set_Strategic_Missile_Ammo_(game::s_game_state& world, uint8_t ammo);
    int16_t Tactical_Missile_Ammo_();
    void Set_Black_Hole_Target_(game::s_combat_context& combat_state, int16_t ship_idx, int8_t owner, bool time_warp);
    void Enable_Initiative_();
    void Trace_Live_Round_(game::s_combat_context& combat_state, int16_t winner);
    const std::vector<std::string>& Round_Trace_();
    bool Destroyed_(int16_t ship_idx);
    uint8_t Black_Hole_Count_(int16_t ship_idx);
    bool Destroyed_With_Black_Hole_State_(int16_t ship_idx);
    uint16_t Black_Hole_Source_(int16_t ship_idx);
    void Set_Maintenance_Ship_(game::s_combat_context& combat_state, int16_t ship_idx, bool time_warp);
    int16_t Shield_Arc_Total_(int16_t ship_idx);
    int Repair_Count_(int16_t ship_idx);
    void Set_Exhausted_Missile_();
    int16_t Missile_Travel_Distance_();
    int8_t Missile_Is_Active_();
    void Set_Depleted_Fighter_Garrison_(game::s_combat_context& combat_state);
    uint8_t Fighter_Count_();
    int16_t Fighter_Ammo_();
    void Set_Deployment_Fleet_(game::s_combat_context& combat_state, game::s_game_state& world,
        int16_t attacker_count,
        int16_t defender_count,
        int8_t size_class,
        bool with_station);
    int Count_Ships_At_(game::s_combat_context& combat_state, int8_t owner, int8_t x, int8_t y);
    bool Defender_Placements_Are_Valid_(game::s_combat_context& combat_state, const game::s_game_state& world);
    void Set_Captured_Ship_(game::s_combat_context& combat_state, game::s_game_state& world,
        int8_t owner, uint8_t previous_owner, uint8_t strategic_speed);
    bool Strategic_Ship_Killed_();
    void Set_Combat_Planet_Size_(int8_t size_class);
    int8_t Combat_Planet_Size_();
    void Prepare_Scroll_(uint8_t interval);
    int Scroll_Draw_Count_();
    int16_t Combat_X_();
    void Set_Defender_Recaptured_Satellite_(game::s_combat_context& combat_state, game::s_game_state& world);
    void Set_Attacker_Captured_Satellite_(game::s_combat_context& combat_state, game::s_game_state& world, bool destroyed = false);
    bool Satellite_Building_Removed_(
        game::s_game_state& world, game::id_colony colony_idx, int16_t building_idx);
} // namespace TEST_COMBINIT

namespace TEST_COMBAT_REPAIR {
    void Reset_(game::s_combat_context& combat_state, game::s_game_state& world);
    void Set_Zero_Speed_Unload_(game::s_game_state& world);
    void Set_Special_(int16_t ship_idx, int16_t special_id);
    void Damage_Special_(int16_t ship_idx, int16_t special_id);
    void Set_Engineer_Bonus_(int16_t player_idx, int16_t amount);
    int Repair_Count_(int16_t ship_idx);
    int16_t Repair_Amount_(int16_t ship_idx);
    int Speed_Calc_Count_();
    uint16_t Drive_Current_Hits_();
    void Set_Subsystem_Unload_(game::s_game_state& world, uint16_t maximum_hits, uint16_t current_hits);
} // namespace TEST_COMBAT_REPAIR

namespace {
    struct s_tactical_fixture {
        std::unique_ptr<game::s_game> storage = std::make_unique<game::s_game>();
        game::s_game& owner = *storage;
        game::s_game_state& world = owner.world;
        test_ships::s_rows ships{world};

        void Reset() {
            TEST_COMBAT_REPAIR::Reset_(owner.Combat(), world);
            owner.combat_progress = {};
        }
    };
}

DOCTEST_TEST_CASE_FIXTURE(s_tactical_fixture, "ordinary combat loading zero-extends strategic ammo") {
    Reset();
    TEST_COMBINIT::Set_Strategic_Missile_Ammo_(world, UINT8_MAX);

    const game::id_ship key{90000};
    auto& state = world;
    ship_slots::Resize(state, 1);
    state.next_ship_id = 90001;
    test_ships::Rows(state).Set_Key_At_Row(0, key);
    COMBINIT::Load_Combat_Ship(owner.Combat(), state, test_ships::Rows(state)[0], key, owner.Combat().combat_data[0], MOX::in_nebula_flag != 0);

    DOCTEST_CHECK(TEST_COMBINIT::Tactical_Missile_Ammo_() == UINT8_MAX);
    DOCTEST_CHECK(owner.Combat().combat_data[0].ship_id == key);
}

DOCTEST_TEST_CASE("display speed scales from half to full drive integrity") {
    DOCTEST_CHECK(COMBINIT::Damaged_Drive_Combat_Speed(12, 10, 10) == 12);
    DOCTEST_CHECK(COMBINIT::Damaged_Drive_Combat_Speed(12, 8, 10) == 7);
    DOCTEST_CHECK(COMBINIT::Damaged_Drive_Combat_Speed(12, 5, 10) == 0);
    DOCTEST_CHECK(COMBINIT::Damaged_Drive_Combat_Speed(12, 3, 10) == 0);
}

DOCTEST_TEST_CASE("display speed safely handles destroyed and absent drives") {
    DOCTEST_CHECK(COMBINIT::Damaged_Drive_Combat_Speed(12, 0, 10) == 0);
    DOCTEST_CHECK(COMBINIT::Damaged_Drive_Combat_Speed(12, 0, 0) == 0);
}

DOCTEST_TEST_CASE_FIXTURE(s_tactical_fixture, "crystal keep retains monster captures and immobilizes retained Crystal ships") {
    struct s_case {
        uint8_t crystal_keep;
        int8_t owner;
        bool retained;
        uint8_t expected_speed;
    };
    const s_case cases[] = {
        {0, NONPLAYER_SHIP_TYPE_CRYSTAL, false, 4},
        {1, NONPLAYER_SHIP_TYPE_CRYSTAL, true, 0},
        {0, NONPLAYER_SHIP_TYPE_DRAGON, false, 4},
        {1, NONPLAYER_SHIP_TYPE_DRAGON, true, 4},
        {0, 1, true, 4},
        {1, 1, true, 4},
    };

    for (const s_case& value : cases) {
        Reset();
        TEST_COMBINIT::Set_Captured_Ship_(owner.Combat(), world, value.owner, 0, 4);
        COMBINIT::crystal_keep = value.crystal_keep;

        COMBINIT::End_Of_Combat(owner, 0, 0, 1);

        DOCTEST_CHECK(
            TEST_COMBINIT::Strategic_Ship_Killed_() == !value.retained);
        DOCTEST_CHECK(
            ships[0].d.speed ==
            value.expected_speed);
        if (value.retained) {
            DOCTEST_CHECK(
                ships[0].owner.code == value.owner);
        }
    }
}

DOCTEST_TEST_CASE_FIXTURE(s_tactical_fixture, "attacker victory removes a satellite recaptured by the defender") {
    for (uint8_t capture_enabled = 0; capture_enabled <= 1; ++capture_enabled) {
        Reset();
        TEST_COMBINIT::Set_Defender_Recaptured_Satellite_(owner.Combat(), world);
        COMBINIT::satellite_capture_enabled = capture_enabled;

        COMBINIT::End_Of_Combat(owner, 0, 0, 1);

        DOCTEST_CHECK(TEST_COMBINIT::Satellite_Building_Removed_(world,
            game::id_colony{0}, BUILDING_STAR_BASE));
        DOCTEST_CHECK(COMBINIT::Take_Captured_Satellite_State(&owner.combat_progress.satellite_capture, game::id_colony{0}) == -1);
    }
}

DOCTEST_TEST_CASE_FIXTURE(s_tactical_fixture, "attacker-captured satellite is retained only when enabled") {
    for (uint8_t capture_enabled = 0; capture_enabled <= 1; ++capture_enabled) {
        Reset();
        TEST_COMBINIT::Set_Attacker_Captured_Satellite_(owner.Combat(), world);
        COMBINIT::satellite_capture_enabled = capture_enabled;

        COMBINIT::End_Of_Combat(owner, 0, 0, 1);

        DOCTEST_CHECK(TEST_COMBINIT::Satellite_Building_Removed_(world,
            game::id_colony{0}, BUILDING_STAR_BASE));
        DOCTEST_CHECK(COMBINIT::Take_Captured_Satellite_State(&owner.combat_progress.satellite_capture, game::id_colony{0}) ==
            (capture_enabled != 0 ? BUILDING_STAR_BASE : -1));
    }
}

DOCTEST_TEST_CASE_FIXTURE(s_tactical_fixture, "destroyed attacker-captured satellite is not retained") {
    Reset();
    TEST_COMBINIT::Set_Attacker_Captured_Satellite_(owner.Combat(), world, true);
    COMBINIT::satellite_capture_enabled = 1;

    COMBINIT::End_Of_Combat(owner, 0, 0, 1);

    DOCTEST_CHECK(TEST_COMBINIT::Satellite_Building_Removed_(world,
        game::id_colony{0}, BUILDING_STAR_BASE));
    DOCTEST_CHECK(COMBINIT::Take_Captured_Satellite_State(&owner.combat_progress.satellite_capture, game::id_colony{0}) == -1);
}

DOCTEST_TEST_CASE_FIXTURE(s_tactical_fixture, "post-battle crew XP respects the configured ceiling and cannot wrap") {
    const uint16_t saved_xp_cap = ERICNET::crew_xp_cap;
    struct s_xp_case {
        uint16_t cap;
        uint16_t before;
        uint16_t after;
    };
    const s_xp_case cases[] = {
        {0, 500, 501},
        {2000, 1200, 1201},
        {2000, 2000, 2000},
        {UINT16_MAX, UINT16_MAX, UINT16_MAX},
    };

    for (const s_xp_case& value : cases) {
        Reset();
        ERICNET::crew_xp_cap = value.cap;
        owner.Combat().combat_total_ship_count = 2;
        constexpr game::id_ship key{90000};
        ship_slots::Resize(world, 1);
        world.next_ship_id = key.id + 1;
        test_ships::Rows(world).Set_Key_At_Row(0, key);
        auto& ship = ship_slots::At(world, 0);
        ship.owner = owner.Combat().attacking_faction;
        ship.officer_id = game::NO_LEADER;
        ship.crew_experience = value.before;
        owner.Combat().combat_data[1].ship_id = key;
        owner.Combat().combat_data[1].owner = ship.owner;
        owner.Combat().combat_data[1].officer_id = game::NO_LEADER;

        COMBINIT::End_Of_Combat(owner, 0, 0, 1);

        DOCTEST_CHECK((world.ships.at(key).crew_experience == value.after));
    }
    ERICNET::crew_xp_cap = saved_xp_cap;
}

DOCTEST_TEST_CASE_FIXTURE(s_tactical_fixture, "survival pods recover more than eight leaders after an expanded battle") {
    Reset();
    const int16_t leader_count = MAX_LEADERS - 1;
    owner.Combat().combat_total_ship_count = leader_count * 2 + 1;
    auto& state = world;
    ship_slots::Resize(state, owner.Combat().combat_total_ship_count - 1);
    state.next_ship_id = 90000u + static_cast<int16_t>(state.ship_slots.size());
    state.players[0].tech_applications[TECH_APP_SURVIVAL_PODS] = TECH_RESEARCH_STATUS_RESEARCHED;
    for (int16_t i = 0; i < leader_count; ++i) {
        const int16_t destroyed_idx = i + 1;
        const int16_t surviving_idx = leader_count + i + 1;
        s_combat_data& destroyed = owner.Combat().combat_data[destroyed_idx];
        const game::id_ship destroyed_key{90000u + static_cast<uint32_t>(destroyed_idx - 1)};
        destroyed.ship_id = destroyed_key;
        destroyed.owner = game::owner_slot{0};
        destroyed.unit_status = 5;
        destroyed.officer_id = leader_slots::Decode(i);
        test_ships::Rows(state).Replace_Row(destroyed_idx - 1, s_ship_data{.officer_id = leader_slots::Decode(i), .id = destroyed_key});
        auto& leader = state.leaders.at(i);
        leader.ship_location = destroyed_key;
        leader.employer = game::id_player{0};
        s_combat_data& surviving = owner.Combat().combat_data[surviving_idx];
        const game::id_ship surviving_key{90000u + static_cast<uint32_t>(surviving_idx - 1)};
        surviving.ship_id = surviving_key;
        surviving.owner = game::owner_slot{0};
        surviving.officer_id = game::NO_LEADER;
        test_ships::Rows(state).Replace_Row(surviving_idx - 1, s_ship_data{.officer_id = game::NO_LEADER, .id = surviving_key});
    }

    COMBINIT::End_Of_Combat(owner, 0, 0, 1);

    for (int16_t i = 0; i < leader_count; ++i) {
        const int16_t surviving_idx = leader_count + i + 1;
        DOCTEST_CHECK(state.leaders.at(i).ship_location == owner.Combat().combat_data[surviving_idx].ship_id);
        DOCTEST_CHECK((test_ships::Rows(state)[surviving_idx - 1].officer_id == leader_slots::Decode(i)));
        DOCTEST_CHECK((owner.Combat().combat_data[surviving_idx].officer_id == leader_slots::Decode(i)));
    }
}

DOCTEST_TEST_CASE_FIXTURE(s_tactical_fixture, "large attacker deployment fills both halves before advancing") {
    Reset();
    TEST_COMBINIT::Set_Deployment_Fleet_(owner.Combat(), world, 18, 0, SHIP_SIZE_HUGE, false);

    COMBINIT::Deploy_Ships(owner.Combat(), world);

    DOCTEST_CHECK(TEST_COMBINIT::Count_Ships_At_(owner.Combat(), 0, 25, 2) == 1);
    DOCTEST_CHECK(TEST_COMBINIT::Count_Ships_At_(owner.Combat(), 0, 22, 30) == 1);
    DOCTEST_CHECK(TEST_COMBINIT::Count_Ships_At_(owner.Combat(), 0, 22, 34) == 1);
}

DOCTEST_TEST_CASE_FIXTURE(s_tactical_fixture, "large defender deployment commits only valid candidates") {
    Reset();
    TEST_COMBINIT::Set_Deployment_Fleet_(owner.Combat(), world, 0, 18, SHIP_SIZE_HUGE, true);

    COMBINIT::Deploy_Ships(owner.Combat(), world);

    DOCTEST_CHECK(TEST_COMBINIT::Defender_Placements_Are_Valid_(owner.Combat(), world));
    DOCTEST_CHECK(TEST_COMBINIT::Count_Ships_At_(owner.Combat(), 1, 58, 30) == 1);
    DOCTEST_CHECK(TEST_COMBINIT::Count_Ships_At_(owner.Combat(), 1, 58, 34) == 1);
}

DOCTEST_TEST_CASE_FIXTURE(s_tactical_fixture, "deployment preserves the configured tactical planet size class") {
    Reset();
    TEST_COMBINIT::Set_Deployment_Fleet_(owner.Combat(), world, 1, 0, SHIP_SIZE_SMALL, false);
    TEST_COMBINIT::Set_Combat_Planet_Size_(SHIP_SIZE_LARGE);

    COMBINIT::Deploy_Ships(owner.Combat(), world);

    DOCTEST_CHECK(TEST_COMBINIT::Combat_Planet_Size_() == SHIP_SIZE_LARGE);
}

DOCTEST_TEST_CASE_FIXTURE(s_tactical_fixture, "500 ships per side deploy without overlap in either orientation") {
    for (int16_t local_player = 0; local_player <= 1; ++local_player) {
        for (int8_t size = SHIP_SIZE_SMALL; size <= SHIP_SIZE_DOOM_STAR; ++size) {
            Reset();
            TEST_COMBINIT::Set_Deployment_Fleet_(owner.Combat(), world, 500, 500, size, true);
            MOX::local_player = legacy_world::Decode_Player_Slot(local_player);
            COMBINIT::Deploy_Ships(owner.Combat(), world);

            DOCTEST_REQUIRE(owner.Combat().combat_total_ship_count == 1002);
            DOCTEST_CHECK(owner.Combat().combat_grid_width == 81);
            DOCTEST_CHECK(owner.Combat().combat_grid_height == 340);
    DOCTEST_CHECK(TEST_COMBINIT::Defender_Placements_Are_Valid_(owner.Combat(), world));
            bool occupied[MAX_COMBAT_GRID_WIDTH][MAX_COMBAT_GRID_HEIGHT] = {};
            for (int16_t i = 1; i < owner.Combat().combat_total_ship_count; ++i) {
                const s_combat_data& ship = owner.Combat().combat_data[i];
                const int footprint = ship.size_class >= SHIP_SIZE_HUGE ? 3
                    : ship.size_class == SHIP_SIZE_SMALL                ? 1
                                                                        : 2;
                DOCTEST_REQUIRE((ship.x >= 0));
                DOCTEST_REQUIRE((ship.y >= 0));
                DOCTEST_REQUIRE(ship.x + footprint <= owner.Combat().combat_grid_width);
                DOCTEST_REQUIRE(ship.y + footprint <= owner.Combat().combat_grid_height);
                for (int x = ship.x; x < ship.x + footprint; ++x) {
                    for (int y = ship.y; y < ship.y + footprint; ++y) {
                        DOCTEST_CHECK_FALSE(occupied[x][y]);
                        occupied[x][y] = true;
                    }
                }
            }
        }
    }
    Reset();
    TEST_COMBINIT::Set_Deployment_Fleet_(owner.Combat(), world, 100, 100, SHIP_SIZE_DOOM_STAR, true);
    COMBINIT::Deploy_Ships(owner.Combat(), world);
    DOCTEST_CHECK(owner.Combat().combat_grid_height == ORIGINAL_COMBAT_GRID_HEIGHT);
}

DOCTEST_TEST_CASE_FIXTURE(s_tactical_fixture, "large battlefield camera clamps and wraps parallax without truncation") {
    Reset();
    game::s_game owner;
    owner.Combat().combat_grid_height = MAX_COMBAT_GRID_HEIGHT;
    MOX::cur_combat_x = 0;
    MOX::cur_combat_y = 0;
    MOX::combat_near_y = 0;
    MOX::combat_mid_y = 0;
    MOX::combat_far_y = 0;
    COMBINIT::Snap_Center_Combat_Screen(owner, 80, 339);
    DOCTEST_CHECK(MOX::cur_combat_x == 49);
    DOCTEST_CHECK(MOX::cur_combat_y == 322);
    DOCTEST_CHECK(MOX::combat_near_y == (322 * 160) % 480);
    DOCTEST_CHECK(MOX::combat_mid_y == (322 * 80) % 480);
    DOCTEST_CHECK(MOX::combat_far_y == (322 * 20) % 480);
    COMBINIT::Snap_Center_Combat_Screen(owner, 0, 0);
    DOCTEST_CHECK(MOX::combat_near_y == 0);
    DOCTEST_CHECK(MOX::combat_mid_y == 0);
    DOCTEST_CHECK(MOX::combat_far_y == 0);
    Reset();
}

DOCTEST_TEST_CASE_FIXTURE(s_tactical_fixture, "special references retain ship index 255 and larger indices") {
    Reset();
    COMBINIT::Init_Special_Devices(owner.Combat(), 500);
    s_combat_data& ship = owner.Combat().combat_data[500];
    DOCTEST_CHECK((ship.stasis_source_idx == COMBAT_SHIP_NONE));
    DOCTEST_CHECK((ship.black_hole_source_idx == COMBAT_SHIP_NONE));
    DOCTEST_CHECK((ship.special_cooldown == COMBAT_SHIP_NONE));
    ship.stasis_source_idx = 255;
    ship.black_hole_source_idx = 999;
    ship.special_cooldown = 1000;
    DOCTEST_CHECK((ship.stasis_source_idx == 255));
    DOCTEST_CHECK((ship.black_hole_source_idx == 999));
    DOCTEST_CHECK((ship.special_cooldown == 1000));
}

DOCTEST_TEST_CASE_FIXTURE(s_tactical_fixture, "time warp BHG phase excludes ordinary ships") {
    Reset();
    TEST_COMBINIT::Enable_Initiative_();
    TEST_COMBINIT::Set_Black_Hole_Target_(owner.Combat(), 1, 0, true);
    TEST_COMBINIT::Set_Black_Hole_Target_(owner.Combat(), 2, 0, false);

    COMBINIT::Increment_Bhg(owner, game::owner_slot{0}, true);

    DOCTEST_CHECK(TEST_COMBINIT::Destroyed_(1));
    DOCTEST_CHECK_FALSE(TEST_COMBINIT::Destroyed_(2));
    DOCTEST_CHECK(TEST_COMBINIT::Black_Hole_Count_(2) == 2);
}

DOCTEST_TEST_CASE_FIXTURE(s_tactical_fixture, "non-initiative BHG phase includes ordinary ships from the active side") {
    Reset();
    TEST_COMBINIT::Set_Black_Hole_Target_(owner.Combat(), 1, 0, false);
    TEST_COMBINIT::Set_Black_Hole_Target_(owner.Combat(), 2, 1, false);

    COMBINIT::Increment_Bhg(owner, game::owner_slot{0}, true);

    DOCTEST_CHECK(TEST_COMBINIT::Destroyed_(1));
    DOCTEST_CHECK_FALSE(TEST_COMBINIT::Destroyed_(2));
    DOCTEST_CHECK(TEST_COMBINIT::Black_Hole_Count_(2) == 2);
}

DOCTEST_TEST_CASE_FIXTURE(s_tactical_fixture, "simultaneous BHG collapses are collected before destruction") {
    Reset();
    TEST_COMBINIT::Enable_Initiative_();
    TEST_COMBINIT::Set_Black_Hole_Target_(owner.Combat(), 1, 0, false);
    TEST_COMBINIT::Set_Black_Hole_Target_(owner.Combat(), 2, 1, false);

    COMBINIT::Increment_Bhg(owner, game::owner_slot{0});

    DOCTEST_CHECK(TEST_COMBINIT::Destroyed_(1));
    DOCTEST_CHECK(TEST_COMBINIT::Destroyed_(2));
    DOCTEST_CHECK(TEST_COMBINIT::Destroyed_With_Black_Hole_State_(1));
    DOCTEST_CHECK(TEST_COMBINIT::Destroyed_With_Black_Hole_State_(2));
    DOCTEST_CHECK(TEST_COMBINIT::Black_Hole_Count_(1) == 0);
    DOCTEST_CHECK(TEST_COMBINIT::Black_Hole_Count_(2) == 0);
    DOCTEST_CHECK(TEST_COMBINIT::Black_Hole_Source_(1) == COMBAT_SHIP_NONE);
    DOCTEST_CHECK(TEST_COMBINIT::Black_Hole_Source_(2) == COMBAT_SHIP_NONE);
}

DOCTEST_TEST_CASE_FIXTURE(s_tactical_fixture, "intermediate initiative maintenance applies only to TWF ships") {
    Reset();
    TEST_COMBINIT::Set_Maintenance_Ship_(owner.Combat(), 1, true);
    TEST_COMBINIT::Set_Maintenance_Ship_(owner.Combat(), 2, false);

    COMBINIT::Recharge_Shields(owner.Combat(), true);
    COMBINIT::Repair_All_Combat_Ships(world, owner.Combat(), true);

    DOCTEST_CHECK(TEST_COMBINIT::Shield_Arc_Total_(1) == 3);
    DOCTEST_CHECK(TEST_COMBINIT::Shield_Arc_Total_(2) == 0);
    DOCTEST_CHECK(TEST_COMBINIT::Repair_Count_(1) == 1);
    DOCTEST_CHECK(TEST_COMBINIT::Repair_Count_(2) == 0);
}

DOCTEST_TEST_CASE_FIXTURE(s_tactical_fixture, "intermediate Time Warp pass does not reactivate ordinary missiles") {
    Reset();
    TEST_COMBINIT::Set_Exhausted_Missile_();

    COMBINIT::Reactivate_Combat_Missiles_For_Pass(owner.Combat(), true);

    DOCTEST_CHECK(TEST_COMBINIT::Missile_Travel_Distance_() == 0);
    DOCTEST_CHECK(TEST_COMBINIT::Missile_Is_Active_() == 0);

    COMBINIT::Reactivate_Combat_Missiles_For_Pass(owner.Combat(), false);

    DOCTEST_CHECK(TEST_COMBINIT::Missile_Travel_Distance_() == 120);
    DOCTEST_CHECK(TEST_COMBINIT::Missile_Is_Active_() == 1);
}

DOCTEST_TEST_CASE_FIXTURE(s_tactical_fixture, "live tactical round preserves pass, collapse, winner and finish checkpoints") {
    Reset();
    TEST_COMBINIT::Set_Exhausted_Missile_();

    DOCTEST_SUBCASE("side-based play runs the Antaran defender first and collapses after its Time Warp pass") {
        TEST_COMBINIT::Trace_Live_Round_(owner.Combat(), 0);
        owner.Combat().attacking_faction = game::owner_slot{1};
        owner.Combat().defending_faction = game::owner_slot{MAX_PLAYERS};
        TEST_COMBINIT::Set_Black_Hole_Target_(owner.Combat(), 1, MAX_PLAYERS, false);
        const auto antaran = std::to_string(MAX_PLAYERS);

        DOCTEST_CHECK(COMBINIT::Run_Live_Tactical_Round(owner) == 0);
        const std::vector<std::string> expected{
            "service", "service", "pass " + antaran, "winner", "plasma 1", "show", "winner",
            "pass 1", "winner", "plasma " + antaran, "show", "winner", "pass warp " + antaran,
            "winner", "collapse 1", "show", "winner", "pass warp 1", "winner",
            "show", "winner", "finish 1"};
        DOCTEST_CHECK(TEST_COMBINIT::Round_Trace_() == expected);
        DOCTEST_CHECK(TEST_COMBINIT::Destroyed_With_Black_Hole_State_(1));
    }

    DOCTEST_SUBCASE("ongoing initiative play runs Time Warp maintenance before the second pass") {
        TEST_COMBINIT::Trace_Live_Round_(owner.Combat(), 0);
        TEST_COMBINIT::Enable_Initiative_();
        TEST_COMBINIT::Set_Maintenance_Ship_(owner.Combat(), 1, true);
        TEST_COMBINIT::Set_Maintenance_Ship_(owner.Combat(), 2, false);

        DOCTEST_CHECK(COMBINIT::Run_Live_Tactical_Round(owner) == 0);
        const auto all = std::to_string(game::NO_OWNER.code);
        const std::vector<std::string> expected{
            "service", "service", "pass 0", "plasma " + all, "winner", "maintain warp", "service",
            "pass warp 0", "plasma warp " + all, "winner", "show", "finish 1"};
        DOCTEST_CHECK(TEST_COMBINIT::Round_Trace_() == expected);
        DOCTEST_CHECK(TEST_COMBINIT::Repair_Count_(1) == 2);
        DOCTEST_CHECK(TEST_COMBINIT::Repair_Count_(2) == 1);
    }

    DOCTEST_SUBCASE("initiative collapse precedes the winner probe and an early win still finishes the round") {
        TEST_COMBINIT::Trace_Live_Round_(owner.Combat(), 1);
        TEST_COMBINIT::Enable_Initiative_();
        TEST_COMBINIT::Set_Black_Hole_Target_(owner.Combat(), 1, 1, true);

        DOCTEST_CHECK(COMBINIT::Run_Live_Tactical_Round(owner) == 1);
        const std::vector<std::string> expected{
            "service", "service", "pass 0", "collapse 1", "plasma " + std::to_string(game::NO_OWNER.code),
            "winner", "show", "finish 1"};
        DOCTEST_CHECK(TEST_COMBINIT::Round_Trace_() == expected);
        DOCTEST_CHECK(TEST_COMBINIT::Destroyed_With_Black_Hole_State_(1));
    }

    DOCTEST_CHECK(owner.Combat().combat_turn == 1);
    DOCTEST_CHECK(TEST_COMBINIT::Missile_Is_Active_() == 1);
}

DOCTEST_TEST_CASE_FIXTURE(s_tactical_fixture, "shield recharge and missile reactivation change only their supplied tactical arena") {
    Reset();
    TEST_COMBINIT::Set_Maintenance_Ship_(owner.Combat(), 1, true);
    TEST_COMBINIT::Set_Maintenance_Ship_(owner.Combat(), 2, false);
    TEST_COMBINIT::Set_Exhausted_Missile_();
    std::array<s_combat_data, 3> units{owner.Combat().combat_data[0], owner.Combat().combat_data[1], owner.Combat().combat_data[2]};
    auto missiles = std::make_unique<s_missile[]>(MAX_COMBAT_FLYERS);
    missiles[0] = owner.Combat().missile[0];
    auto context = std::make_unique<game::s_combat_context>();
    context->combat_data = units.data();
    context->missile = missiles.get();
    context->combat_total_ship_count = units.size();

    COMBINIT::Recharge_Shields(*context, true);
    DOCTEST_CHECK(units[1].shield_arc_current[0] > 0);
    DOCTEST_CHECK(units[2].shield_arc_current[0] == 0);
    DOCTEST_CHECK(TEST_COMBINIT::Shield_Arc_Total_(1) == 0);
    COMBINIT::Reactivate_Combat_Missiles_For_Pass(*context, false);
    DOCTEST_CHECK((missiles[0].travel_dist == 120));
    DOCTEST_CHECK(TEST_COMBINIT::Missile_Travel_Distance_() == 0);

}

DOCTEST_TEST_CASE_FIXTURE(s_tactical_fixture, "fighter garrison replacement restores fixed ammunition") {
    Reset();
    TEST_COMBINIT::Set_Depleted_Fighter_Garrison_(owner.Combat());

    COMBINIT::End_Of_Turn_Bookeeping(owner);

    DOCTEST_CHECK(TEST_COMBINIT::Fighter_Count_() == 5);
    DOCTEST_CHECK(TEST_COMBINIT::Fighter_Ammo_() == 1);
}

DOCTEST_TEST_CASE_FIXTURE(s_tactical_fixture, "zero-base-speed ships unload without an endless drive repair loop") {
    Reset();
    TEST_COMBAT_REPAIR::Set_Zero_Speed_Unload_(world);

    COMBINIT::Unload_Combat_Ship(world, owner.Combat(), 0);

    DOCTEST_CHECK(TEST_COMBAT_REPAIR::Speed_Calc_Count_() == 0);
    DOCTEST_CHECK(TEST_COMBAT_REPAIR::Drive_Current_Hits_() == 10);
    DOCTEST_CHECK(ships[0].drive_damage_percent == 0);
}

DOCTEST_TEST_CASE_FIXTURE(s_tactical_fixture, "subsystem damage writeback accepts the unsigned word domain") {
    const uint16_t maximum_hits[] = {32767, 32768, UINT16_MAX};

    for (uint16_t maximum : maximum_hits) {
        Reset();
        TEST_COMBAT_REPAIR::Set_Subsystem_Unload_(world, maximum, maximum / 2);

        COMBINIT::Unload_Combat_Ship(world, owner.Combat(), 0);

        DOCTEST_CHECK(ships[0].drive_damage_percent == 50);
        DOCTEST_CHECK(ships[0].shield_damage_percent == 50);
        DOCTEST_CHECK(ships[0].computer_damage == 100);
    }
}

DOCTEST_TEST_CASE_FIXTURE(s_tactical_fixture, "combat writeback follows a ship key across reordered and reused rows") {
    Reset();
    TEST_COMBAT_REPAIR::Set_Subsystem_Unload_(world, 200, 100);
    auto& state = world;
    const game::id_ship original{90000};
    const game::id_ship unrelated{90001};
    const game::id_ship replacement{90002};
    ship_slots::Resize(state, 2);
    state.next_ship_id = 90003;
    test_ships::Rows(state).Set_Key_At_Row(0, original);
    test_ships::Rows(state).Replace_Row(1, s_ship_data{.id = unrelated});
    owner.Combat().combat_data[0].ship_id = original;
    test_ships::Rows(state).Swap_Rows(0, 1);
    COMBINIT::Unload_Combat_Ship(world, owner.Combat(), 0);
    DOCTEST_CHECK((test_ships::Rows(state)[1].shield_damage_percent == 50));
    DOCTEST_CHECK((test_ships::Rows(state)[0].shield_damage_percent == 0));

    test_ships::Rows(state).Replace_Row(1, s_ship_data{.id = replacement});
    COMBINIT::Unload_Combat_Ship(world, owner.Combat(), 0);
    DOCTEST_CHECK((test_ships::Rows(state)[1].shield_damage_percent == 0));
    DOCTEST_CHECK((test_ships::Rows(state)[0].shield_damage_percent == 0));
}

DOCTEST_TEST_CASE_FIXTURE(s_tactical_fixture, "regeneration remains disabled by default") {
    Reset();
    TEST_COMBAT_REPAIR::Set_Special_(0, SPECIAL_REGENERATION);

    COMBINIT::Repair_All_Combat_Ships(world, owner.Combat());

    DOCTEST_CHECK(TEST_COMBAT_REPAIR::Repair_Count_(0) == 0);
}

DOCTEST_TEST_CASE_FIXTURE(s_tactical_fixture, "denied scroll polls still advance acceleration") {
    Reset();
    game::s_game owner;
    TEST_COMBINIT::Prepare_Scroll_(1);
    COMBINIT::Scroll_Combat_Screen(owner);

    TEST_COMBINIT::Prepare_Scroll_(1);
    COMBINIT::Scroll_Combat_Screen(owner);

    DOCTEST_CHECK(TEST_COMBINIT::Scroll_Draw_Count_() == 1);
    DOCTEST_CHECK(TEST_COMBINIT::Combat_X_() == 7);
}

DOCTEST_TEST_CASE_FIXTURE(s_tactical_fixture, "zero scroll interval remains unrestricted") {
    Reset();
    game::s_game owner;
    TEST_COMBINIT::Prepare_Scroll_(0);

    COMBINIT::Scroll_Combat_Screen(owner);

    DOCTEST_CHECK(TEST_COMBINIT::Scroll_Draw_Count_() == 1);
    DOCTEST_CHECK(TEST_COMBINIT::Combat_X_() == 9);
}

DOCTEST_TEST_CASE_FIXTURE(s_tactical_fixture, "working regeneration uses its configured repair rate") {
    Reset();
    COMBINIT::amoeba_regeneration = 1;
    COMBINIT::repair_rate.regen = 27;
    TEST_COMBAT_REPAIR::Set_Special_(0, SPECIAL_REGENERATION);

    COMBINIT::Repair_All_Combat_Ships(world, owner.Combat());

    DOCTEST_CHECK(TEST_COMBAT_REPAIR::Repair_Amount_(0) == 27);
}

DOCTEST_TEST_CASE_FIXTURE(s_tactical_fixture, "regeneration is additive with other repair sources") {
    Reset();
    COMBINIT::amoeba_regeneration = 1;
    COMBINIT::repair_rate = {7, 11, 13};
    TEST_COMBAT_REPAIR::Set_Special_(0, SPECIAL_AUTOMATED_REPAIR_UNIT);
    TEST_COMBAT_REPAIR::Set_Special_(0, SPECIAL_REGENERATION);
    world.players[0].traits[TRAIT_CYBERNETIC] = 1;
    TEST_COMBAT_REPAIR::Set_Engineer_Bonus_(0, 4);

    COMBINIT::Repair_All_Combat_Ships(world, owner.Combat());

    DOCTEST_CHECK(TEST_COMBAT_REPAIR::Repair_Amount_(0) == 35);
}

DOCTEST_TEST_CASE_FIXTURE(s_tactical_fixture, "Cybernetic repair rate uses the complete unsigned byte domain") {
    const uint8_t rates[] = {0, 127, 128, 255};

    for (uint8_t rate : rates) {
        Reset();
        COMBINIT::repair_rate.cyber = rate;
        world.players[0].traits[TRAIT_CYBERNETIC] = 1;

        COMBINIT::Repair_All_Combat_Ships(world, owner.Combat());

        DOCTEST_CHECK(TEST_COMBAT_REPAIR::Repair_Count_(0) == (rate != 0));
        if (rate != 0) {
            DOCTEST_CHECK(TEST_COMBAT_REPAIR::Repair_Amount_(0) == rate);
        }
    }
}

DOCTEST_TEST_CASE_FIXTURE(s_tactical_fixture, "unsigned repair sources accumulate without low-word wrapping") {
    Reset();
    COMBINIT::amoeba_regeneration = 1;
    COMBINIT::repair_rate = {255, 255, 255};
    TEST_COMBAT_REPAIR::Set_Special_(0, SPECIAL_AUTOMATED_REPAIR_UNIT);
    TEST_COMBAT_REPAIR::Set_Special_(0, SPECIAL_REGENERATION);
    world.players[0].traits[TRAIT_CYBERNETIC] = 1;
    TEST_COMBAT_REPAIR::Set_Engineer_Bonus_(0, 4);

    COMBINIT::Repair_All_Combat_Ships(world, owner.Combat());

    DOCTEST_CHECK(TEST_COMBAT_REPAIR::Repair_Amount_(0) == 769);
}

DOCTEST_TEST_CASE_FIXTURE(s_tactical_fixture, "repair accumulation saturates at the repair API boundary") {
    Reset();
    COMBINIT::repair_rate.cyber = 255;
    world.players[0].traits[TRAIT_CYBERNETIC] = 1;
    TEST_COMBAT_REPAIR::Set_Engineer_Bonus_(0, INT16_MAX);

    COMBINIT::Repair_All_Combat_Ships(world, owner.Combat());

    DOCTEST_CHECK(TEST_COMBAT_REPAIR::Repair_Amount_(0) == INT16_MAX);
}

DOCTEST_TEST_CASE_FIXTURE(s_tactical_fixture, "damaged regeneration does not repair") {
    Reset();
    COMBINIT::amoeba_regeneration = 1;
    TEST_COMBAT_REPAIR::Set_Special_(0, SPECIAL_REGENERATION);
    TEST_COMBAT_REPAIR::Damage_Special_(0, SPECIAL_REGENERATION);

    COMBINIT::Repair_All_Combat_Ships(world, owner.Combat());

    DOCTEST_CHECK(TEST_COMBAT_REPAIR::Repair_Count_(0) == 0);
}
