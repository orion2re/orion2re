#include "pch.h"
#include "../fixtures/ship_rows.h"
#include "../fixtures/star_roster.h"
#include "../fixtures/colony_roster.h"
#include "../fixtures/planet_roster.h"

namespace CMBTMIS {
    void Reset_Fighter_Pursuit_History(game::s_combat_context&) {}
} // namespace CMBTMIS

void Legacy_Qsort(void* base, size_t count, size_t width, legacy_qsort_compare compare) {
    uint8_t* bytes = static_cast<uint8_t*>(base);
    for (size_t end = count; end > 1; --end) {
        for (size_t index = 1; index < end; ++index) {
            uint8_t* previous = bytes + (index - 1) * width;
            uint8_t* current = bytes + index * width;
            if (compare(previous, current) <= 0) {
                continue;
            }
            for (size_t offset = 0; offset < width; ++offset) {
                const uint8_t value = previous[offset];
                previous[offset] = current[offset];
                current[offset] = value;
            }
        }
    }
}

namespace {
    s_combat_data combat_data[MAX_COMBAT_SHIPS];
    s_missile missiles[MAX_COMBAT_FLYERS];

    int16_t engineer_bonus[MAX_PLAYERS];
    int16_t repair_amount[4];
    int repair_count[4];
    bool destroyed[4];
    bool destroyed_with_black_hole_state[4];
    int speed_calc_count;
    bool strategic_ship_killed;
    int scroll_draw_count;
    bool satellite_building_removed;
    game::id_colony removed_colony_idx = game::NO_COLONY;
    int16_t removed_building_idx;
    bool record_round;
    int16_t round_winner;
    std::vector<std::string> round_trace;

    void Trace_Round(std::string step) {
        if (record_round) round_trace.push_back(std::move(step));
    }
}

namespace TEST_COMBAT_REPAIR {
    static game::id_ship Bind_Ship(game::s_game_state& state, int row) {
        ship_slots::Resize(state, std::max<int>(static_cast<int16_t>(state.ship_slots.size()), row + 1));
        const game::id_ship key{90000u + static_cast<uint32_t>(row)};
        state.next_ship_id = std::max(state.next_ship_id, key.id + 1);
        test_ships::Rows(state).Set_Key_At_Row(row, key);
        return key;
    }

    void Reset_(game::s_combat_context& combat_state, game::s_game_state& world) {
        combat_state.combat_data = ::combat_data;
        combat_state.missile = missiles;
        memset(combat_data, 0, sizeof(combat_data));
        memset(missiles, 0, sizeof(missiles));
        memset(engineer_bonus, 0, sizeof(engineer_bonus));
        memset(repair_amount, 0, sizeof(repair_amount));
        memset(repair_count, 0, sizeof(repair_count));
        memset(destroyed, 0, sizeof(destroyed));
        memset(destroyed_with_black_hole_state, 0,
               sizeof(destroyed_with_black_hole_state));
        world = std::move(*std::make_unique<game::s_game_state>());
        test_ships::Rows(world).resize(MAX_COMBAT_SHIPS);
        memset(TECHDATA::weapons, 0, sizeof(TECHDATA::weapons));
        memset(TECHDATA::hull_data, 0, sizeof(TECHDATA::hull_data));
        speed_calc_count = 0;
        strategic_ship_killed = false;
        scroll_draw_count = 0;
        satellite_building_removed = false;
        removed_colony_idx = game::NO_COLONY;
        removed_building_idx = -1;
        record_round = false;
        round_trace.clear();
        round_winner = 0;

        combat_state.combat_total_ship_count = 2;
        test_stars::Resize(2, world);
        world.player_count = 2;
        combat_state.attacking_faction = game::owner_slot{0};
        combat_state.defending_faction = game::owner_slot{1};
        MOX::local_player = game::id_player{0};
        MOX::net_flag = 0;
        combat_state.cmbt_colony_id = game::NO_COLONY;
        MOX::bio_weapon_flag = 0;
        combat_data[0].owner = game::owner_slot{0};
        combat_data[1].owner = game::owner_slot{1};
        combat_data[0].stasis_source_idx = COMBAT_SHIP_NONE;
        combat_data[1].stasis_source_idx = COMBAT_SHIP_NONE;
        combat_data[0].black_hole_source_idx = COMBAT_SHIP_NONE;
        combat_data[1].black_hole_source_idx = COMBAT_SHIP_NONE;
        combat_state.combat_grid_width = ORIGINAL_COMBAT_GRID_WIDTH;
        combat_state.combat_grid_height = ORIGINAL_COMBAT_GRID_HEIGHT;
        MOX::combat_init = 0;
        COMBINIT::amoeba_regeneration = 0;
        COMBINIT::crystal_keep = 0;
        COMBINIT::satellite_capture_enabled = 0;
        COMBINIT::real_attack_flag = 0;
        COMBINIT::repair_rate = {10, 20, 20};
    }

    void Set_Zero_Speed_Unload_(game::s_game_state& world) {
        combat_data[0].ship_id = Bind_Ship(world, 0);
        combat_data[0].current_speed = 0;
        combat_data[0].drive_current_hits = 0;
        combat_data[0].drive_max_hits = 10;
        test_ships::Rows(world)[0].d.combat_speed = 0;
    }

    int Speed_Calc_Count_() {
        return speed_calc_count;
    }

    uint16_t Drive_Current_Hits_() {
        return combat_data[0].drive_current_hits;
    }

    void Set_Subsystem_Unload_(game::s_game_state& world, uint16_t maximum_hits, uint16_t current_hits) {
        combat_data[0].ship_id = Bind_Ship(world, 0);
        combat_data[0].current_speed = 1;
        combat_data[0].drive_max_hits = maximum_hits;
        combat_data[0].drive_current_hits = current_hits;
        combat_data[0].shield_max_hits = maximum_hits;
        combat_data[0].shield_current_hits = current_hits;
        combat_data[0].computer_max_hits = maximum_hits;
        combat_data[0].computer_current_hits = maximum_hits - 100;
        test_ships::Rows(world)[0].d.combat_speed = 1;
    }

    void Set_Special_(int16_t ship_idx, int16_t special_id) {
        combat_data[ship_idx].special_device_flags[special_id / 8] |=
            (uint8_t)(1u << (special_id % 8));
    }

    void Damage_Special_(int16_t ship_idx, int16_t special_id) {
        combat_data[ship_idx].special_device_damage_flags[special_id / 8] |=
            (uint8_t)(1u << (special_id % 8));
    }

    void Set_Engineer_Bonus_(int16_t player_idx, int16_t amount) {
        engineer_bonus[player_idx] = amount;
    }

    int Repair_Count_(int16_t ship_idx) {
        return repair_count[ship_idx];
    }

    int16_t Repair_Amount_(int16_t ship_idx) {
        return repair_amount[ship_idx];
    }

    void Set_Black_Hole_Target_(game::s_combat_context& combat_state, int16_t ship_idx, int8_t owner, bool time_warp) {
        s_combat_data& ship = combat_data[ship_idx];
        ship.owner = game::owner_slot{static_cast<int>(owner)};
        ship.stasis_source_idx = COMBAT_SHIP_NONE;
        ship.black_hole_source_idx = 0;
        ship.black_hole_flag = 2;
        if (time_warp) {
            Set_Special_(ship_idx, SPECIAL_TIME_WARP_FACILITATOR);
        }
        combat_state.combat_total_ship_count = 4;
    }

    void Enable_Initiative_() {
        MOX::combat_init = 1;
    }

    bool Destroyed_(int16_t ship_idx) {
        return destroyed[ship_idx];
    }

    uint8_t Black_Hole_Count_(int16_t ship_idx) {
        return combat_data[ship_idx].black_hole_flag;
    }

    bool Destroyed_With_Black_Hole_State_(int16_t ship_idx) {
        return destroyed_with_black_hole_state[ship_idx];
    }

    uint16_t Black_Hole_Source_(int16_t ship_idx) {
        return combat_data[ship_idx].black_hole_source_idx;
    }

    void Set_Maintenance_Ship_(game::s_combat_context& combat_state, int16_t ship_idx, bool time_warp) {
        s_combat_data& ship = combat_data[ship_idx];
        ship.owner = game::owner_slot{0};
        ship.unit_status = 0;
        ship.stasis_source_idx = COMBAT_SHIP_NONE;
        ship.shield_type = 1;
        ship.shield_current_hits = 1;
        ship.shield_arc_max = 10;
        Set_Special_(ship_idx, SPECIAL_AUTOMATED_REPAIR_UNIT);
        if (time_warp) {
            Set_Special_(ship_idx, SPECIAL_TIME_WARP_FACILITATOR);
        }
        combat_state.combat_total_ship_count = 3;
    }

    int16_t Shield_Arc_Total_(int16_t ship_idx) {
        int16_t total = 0;
        for (int16_t arc = 0; arc < 4; ++arc) {
            total += combat_data[ship_idx].shield_arc_current[arc];
        }
        return total;
    }
}

namespace TEST_COMBINIT {
    void Trace_Live_Round_(game::s_combat_context& combat_state, int16_t winner) {
        record_round = true;
        round_winner = winner;
        combat_state.combat_turn = 0;
        MOX::super_fast_flag = 1;
        combat_data[0].unit_status = 5;
    }

    const std::vector<std::string>& Round_Trace_() { return round_trace; }
    void Set_Exhausted_Missile_() {
        missiles[0].type = WEAPON_NUCLEAR_MISSILE;
        missiles[0].speed = 6;
        missiles[0].travel_dist = 0;
        missiles[0].is_active = 0;
    }

    int16_t Missile_Travel_Distance_() {
        return missiles[0].travel_dist;
    }

    int8_t Missile_Is_Active_() {
        return missiles[0].is_active;
    }

    void Set_Depleted_Fighter_Garrison_(game::s_combat_context& combat_state) {
        combat_data[0].unit_status = 0;
        combat_data[0].weapons[0].weapon_id = WEAPON_INTERCEPTOR;
        combat_data[0].weapons[0].count = 0;
        combat_data[0].weapons[0].ammo = 0;
        TECHDATA::weapons[WEAPON_INTERCEPTOR].type = WEAPON_TYPE_FIGHTER;
        combat_state.combat_turn = 10;
        COMBINIT::ground_defense.garrison_interceptors = 5;
        COMBINIT::ground_defense.garrison_ammo = 2;
        COMBINIT::ground_defense.garrison_turns_to_replace = 10;
    }

    uint8_t Fighter_Count_() {
        return combat_data[0].weapons[0].count;
    }

    int16_t Fighter_Ammo_() {
        return combat_data[0].weapons[0].ammo;
    }

    void Set_Captured_Ship_(game::s_combat_context& combat_state, game::s_game_state& world,
        int8_t owner, uint8_t previous_owner, uint8_t strategic_speed) {
        auto ships = test_ships::Rows(world);
        combat_data[1] = {};
        ships[0] = {};

        combat_state.attacking_faction = game::owner_slot{static_cast<int>(owner)};
        combat_state.defending_faction = game::owner_slot{static_cast<int>(previous_owner)};

        combat_data[1].owner = game::owner_slot{static_cast<int>(owner)};
        combat_data[1].previous_owner = game::owner_slot{static_cast<int>(previous_owner)};
        combat_data[1].ship_id = TEST_COMBAT_REPAIR::Bind_Ship(world, 0);
        combat_data[1].officer_id = game::NO_LEADER;
        combat_data[1].is_captured = 1;

        ships[0].owner = game::owner_slot{static_cast<int>(previous_owner)};
        ships[0].officer_id = game::NO_LEADER;
        ships[0].d.speed = strategic_speed;
        ships[0].d.combat_speed = 0;
    }

    bool Strategic_Ship_Killed_() {
        return strategic_ship_killed;
    }

    void Prepare_Scroll_(uint8_t interval) {
        COMBINIT::scroll_interval = interval;
        MOX::cur_combat_x = 10;
        MOX::cur_combat_y = 10;
        scroll_draw_count = 0;
    }

    int Scroll_Draw_Count_() {
        return scroll_draw_count;
    }

    int16_t Combat_X_() {
        return MOX::cur_combat_x;
    }

    void Set_Defender_Recaptured_Satellite_(game::s_combat_context& combat_state, game::s_game_state& world) {
        combat_state.cmbt_colony_id = game::id_colony{0};
        test_colonies::Record(0, world).buildings[BUILDING_STAR_BASE] = 1;
        combat_data[1] = {};
        combat_data[1].owner = combat_state.defending_faction;
        combat_data[1].ship_id = game::NO_SHIP;
        combat_data[1].ftl_type = DRIVE_NO_DRIVE;
        combat_data[1].unit_status = 0;
    }

    void Set_Attacker_Captured_Satellite_(game::s_combat_context& combat_state, game::s_game_state& world, bool destroyed) {
        Set_Defender_Recaptured_Satellite_(combat_state, world);
        combat_data[1].owner = combat_state.attacking_faction;
        if (destroyed) {
            combat_data[1].unit_status = 5;
        }
    }

    bool Satellite_Building_Removed_(
        game::s_game_state& world, game::id_colony colony_idx, int16_t building_idx) {
        return satellite_building_removed &&
            removed_colony_idx == colony_idx &&
            removed_building_idx == building_idx &&
            test_colonies::Record(colony_idx.id, world).buildings[building_idx] == 0;
    }

    void Set_Strategic_Missile_Ammo_(game::s_game_state& world, uint8_t ammo) {
        auto& ship = test_ships::Rows(world)[0];
        ship.owner = game::owner_slot{0};
        ship.officer_id = game::NO_LEADER;
        ship.d.ship_type = SHIP_TYPE_COMBAT;
        ship.d.ship_weapon[0].type = WEAPON_NUCLEAR_MISSILE;
        ship.d.ship_weapon[0].current_count = 1;
        ship.d.ship_weapon[0].ammo = (int8_t)ammo;
        TECHDATA::weapons[WEAPON_NUCLEAR_MISSILE].type = WEAPON_TYPE_MISSILE;
    }

    int16_t Tactical_Missile_Ammo_() {
        return combat_data[0].weapons[0].ammo;
    }

    void Set_Black_Hole_Target_(game::s_combat_context& combat_state, int16_t ship_idx, int8_t owner, bool time_warp) {
        TEST_COMBAT_REPAIR::Set_Black_Hole_Target_(combat_state, ship_idx, owner, time_warp);
    }

    void Enable_Initiative_() {
        TEST_COMBAT_REPAIR::Enable_Initiative_();
    }

    bool Destroyed_(int16_t ship_idx) {
        return TEST_COMBAT_REPAIR::Destroyed_(ship_idx);
    }

    uint8_t Black_Hole_Count_(int16_t ship_idx) {
        return TEST_COMBAT_REPAIR::Black_Hole_Count_(ship_idx);
    }

    bool Destroyed_With_Black_Hole_State_(int16_t ship_idx) {
        return TEST_COMBAT_REPAIR::Destroyed_With_Black_Hole_State_(ship_idx);
    }

    uint16_t Black_Hole_Source_(int16_t ship_idx) {
        return TEST_COMBAT_REPAIR::Black_Hole_Source_(ship_idx);
    }

    void Set_Maintenance_Ship_(game::s_combat_context& combat_state, int16_t ship_idx, bool time_warp) {
        TEST_COMBAT_REPAIR::Set_Maintenance_Ship_(combat_state, ship_idx, time_warp);
    }

    int16_t Shield_Arc_Total_(int16_t ship_idx) {
        return TEST_COMBAT_REPAIR::Shield_Arc_Total_(ship_idx);
    }

    int Repair_Count_(int16_t ship_idx) {
        return TEST_COMBAT_REPAIR::Repair_Count_(ship_idx);
    }

    void Set_Deployment_Fleet_(game::s_combat_context& combat_state, game::s_game_state& world,
        int16_t attacker_count,
        int16_t defender_count,
        int8_t size_class,
        bool with_station) {
        int16_t combat_idx = 1;
        if (with_station) {
            combat_data[combat_idx].owner = game::owner_slot{1};
            combat_data[combat_idx].ship_id = game::NO_SHIP;
            combat_data[combat_idx].ftl_type = DRIVE_NO_DRIVE;
            combat_data[combat_idx].size_class = SHIP_SIZE_HUGE;
            ++combat_idx;
            combat_state.cmbt_colony_id = game::id_colony{0};
            test_colonies::Record(0, world).planet_id = game::id_planet{0};
            test_planets::Record(0, world).size = PLANET_SIZE_MEDIUM;
        }

        for (int16_t i = 0; i < attacker_count; ++i) {
            combat_data[combat_idx].owner = game::owner_slot{0};
            combat_data[combat_idx].ship_id = TEST_COMBAT_REPAIR::Bind_Ship(world, combat_idx);
            combat_data[combat_idx].size_class = size_class;
            ++combat_idx;
        }
        for (int16_t i = 0; i < defender_count; ++i) {
            combat_data[combat_idx].owner = game::owner_slot{1};
            combat_data[combat_idx].ship_id = TEST_COMBAT_REPAIR::Bind_Ship(world, combat_idx);
            combat_data[combat_idx].size_class = size_class;
            ++combat_idx;
        }
        combat_state.combat_total_ship_count = combat_idx;
    }

    void Set_Combat_Planet_Size_(int8_t size_class) {
        combat_data[0].size_class = size_class;
    }

    int8_t Combat_Planet_Size_() {
        return combat_data[0].size_class;
    }

    int Count_Ships_At_(game::s_combat_context& combat_state, int8_t owner, int8_t x, int8_t y) {
        int count = 0;
        for (int16_t i = 1; i < combat_state.combat_total_ship_count; ++i) {
            const s_combat_data* ship = &combat_data[i];
            if (!COMBINIT::Is_Combat_Satellite(combat_state, ship) &&
                ship->owner.code == owner &&
                ship->x == x &&
                ship->y == y) {
                ++count;
            }
        }
        return count;
    }

    bool Defender_Placements_Are_Valid_(game::s_combat_context& combat_state, const game::s_game_state& world) {
        int16_t stationary_ship_idx = -1;
        for (int16_t i = 1; i < combat_state.combat_total_ship_count; ++i) {
            if (COMBINIT::Is_Combat_Satellite(combat_state, &combat_data[i])) {
                stationary_ship_idx = i;
                break;
            }
        }

        for (int16_t i = 1; i < combat_state.combat_total_ship_count; ++i) {
            const s_combat_data* ship = &combat_data[i];
            if (!COMBINIT::Is_Combat_Satellite(combat_state, ship) &&
                ship->owner != combat_state.attacking_faction &&
                COMBINIT::Ship_Can_Deploy_At(combat_state, world,
                    ship->x, ship->y, stationary_ship_idx) == 0) {
                return false;
            }
        }
        return true;
    }
}

namespace MOX {
    int16_t super_fast_flag;
    s_settings settings{};

    int16_t bio_weapon_flag;
    int16_t net_flag;
    uint16_t combat_init;
    int16_t cur_combat_x;
    int16_t cur_combat_y;
    int16_t combat_near_x;
    int16_t combat_near_y;
    int16_t combat_mid_x;
    int16_t combat_mid_y;
    int16_t combat_far_x;
    int16_t combat_far_y;
    int16_t last_ship_status;
    int16_t in_nebula_flag;

}

namespace TECHDATA {
    s_tech_hull_data hull_data[HULL_CLASS_COUNT];
    s_tech_weapon_data weapons[WEAPON_COUNT];

    int32_t Shield_Strength(int16_t, int16_t) {
        return 0;
    }

    int32_t Apply_Multi_Phased_Shields_Bonus(int32_t shield_strength) {
        return shield_strength;
    }
}

namespace COMBAT1 {
    int16_t Calc_Current_Speed(const game::s_game_state&, const game::s_combat_context&, int16_t) {
        speed_calc_count++;
        return 0;
    }

    void Update_Phasing_Cloak_Timers(game::s_game&, game::s_combat_context& combat_state, bool warp) {
        Trace_Round(warp ? "maintain warp" : "finish " + std::to_string(combat_state.combat_turn));
    }

    void Do_Combat_Turn(game::s_game&, game::owner_slot owner, int16_t warp) {
        Trace_Round(std::string(warp ? "pass warp " : "pass ") + std::to_string(owner.code));
    }

    int16_t Check_For_Winner(game::s_combat_context& combat_state, const game::s_game_state&) {
        Trace_Round("winner");
        return round_winner;
    }

    void Assign_Combat_Grids(game::s_combat_context& combat_state, const game::s_game_state&, int16_t) {
    }

    void Add_Tactical_Combat_Fields(game::s_combat_context& combat_state, const game::s_game_state&) {
    }
}

namespace mouse {
    int16_t __cdecl Pointer_X() {
        return scroll_draw_count == 0 ? 0 : 100;
    }

    int16_t __cdecl Pointer_Y() {
        return 100;
    }
}

namespace video {
    void __cdecl Set_Page_Off() {
    }
}

namespace CMBTDRW1 {
    void Draw_Super_Fast_Screen(game::s_game&) { Trace_Round("show"); }
    void Refresh_Combat_Screen_Full(game::s_game&) {
    }

    void Scroll_Draw_Combat_Screen(game::s_game&) {
        ++scroll_draw_count;
    }
}

namespace RUSS {
    void __cdecl Mox_Update(game::s_game&) { Trace_Round("service"); }
    void Mox_Sync_Update(game::s_game&) {}
}

namespace INITSHIP {
    int16_t Best_Warp_Drive(game::owner_slot) {
        return DRIVE_NO_DRIVE;
    }

    int16_t Best_Warp_Drive(const game::s_game_state&, game::owner_slot owner) { return Best_Warp_Drive(owner); }

    int16_t Get_Ship_Armor_Hits(const s_ship_data&) {
        return 0;
    }

    int16_t Get_Ship_Structure(const s_ship_data&, bool) {
        return 0;
    }
}

namespace struct_ {
    int16_t __cdecl Test_Bit_Field(void* bit_field, uint16_t bit_index) {
        const uint8_t* bytes = static_cast<const uint8_t*>(bit_field);
        return (bytes[bit_index / 8] >> (bit_index % 8)) & 1;
    }
}

namespace CMBTMOV1 {
    int8_t __cdecl Ship_Is_In_Stasis(game::s_combat_context& combat_state, int16_t ship_idx) {
        return combat_state.combat_data[ship_idx].stasis_source_idx != COMBAT_SHIP_NONE;
    }


    bool __cdecl Ship_In_Black_Hole(game::s_combat_context& combat_state, int16_t ship_idx) {
        return combat_state.combat_data[ship_idx].black_hole_source_idx != COMBAT_SHIP_NONE;
    }
}

namespace CMBTFIRE {
    void Destroy_Ship(game::s_combat_context& combat_state, game::s_game&, int16_t ship_idx, int16_t, int16_t, int16_t) {
        Trace_Round("collapse " + std::to_string(ship_idx));
        destroyed[ship_idx] = true;
        destroyed_with_black_hole_state[ship_idx] =
            combat_state.combat_data[ship_idx].black_hole_flag == 3 &&
            combat_state.combat_data[ship_idx].black_hole_source_idx != COMBAT_SHIP_NONE;
        combat_state.combat_data[ship_idx].unit_status = 5;
        for (int16_t i = 1; i < combat_state.combat_total_ship_count; ++i) {
            combat_state.combat_data[i].black_hole_source_idx = COMBAT_SHIP_NONE;
        }
    }
}

namespace CMBTFIR2 {
    s_combat_bonus combat_bonus = {};

    int16_t Offensive_Combat_Bonus(const game::s_game_state&, const game::s_combat_context&, int16_t) { return 0; }
    int16_t Defensive_Combat_Bonus(const game::s_game_state&, const game::s_combat_context&, int16_t, int16_t) { return 0; }

    int16_t Engineer_Bonus(const game::s_game_state&, game::id_leader) { return 0; }

    void __cdecl Clear_Internal_Space(s_combat_data*) {
    }

    int16_t Get_Fleet_Engineer_Bonus(const game::s_game_state&, const game::s_combat_context&, game::owner_slot owner) {
        const auto player_idx = owner.code;
        return player_idx >= 0 && player_idx < MAX_PLAYERS
            ? engineer_bonus[player_idx]
            : 0;
    }

    void Repair_Combat_Ship(const game::s_game_state&, game::s_combat_context&, int16_t ship_idx, int16_t amount, bool) {
        repair_count[ship_idx]++;
        repair_amount[ship_idx] = amount;
    }

    void __cdecl Init_Internal_Space(game::s_combat_context& combat_state, s_combat_data*) {
    }

    void Init_Internal_Space(game::s_combat_context& combat_state, s_combat_data& unit, int16_t) { Init_Internal_Space(combat_state, &unit); }
}

namespace CMBTAI {
    int16_t fleet_target;
}

namespace COMBINIT {
    void Plasma_Web_Damage(game::s_game&, game::owner_slot owner, bool warp) {
        Trace_Round(std::string(warp ? "plasma warp " : "plasma ") + std::to_string(owner.code));
    }
}

namespace ERICNET {
    void Remove_Building(game::s_game& owner, game::id_colony id, int16_t building_idx) {
        auto& world = owner.world;
        satellite_building_removed = true;
        removed_colony_idx = id;
        removed_building_idx = building_idx;
        world.colonies.at(id).buildings[building_idx] = 0;
    }
}

namespace OFFICER {
    void __cdecl Move_Officer_To_Pool(game::id_leader) {
    }

    void __cdecl Kill_Officer(game::id_leader) {
    }

    void Move_Officer_To_Pool(game::s_game&, game::id_leader officer) { Move_Officer_To_Pool(officer); }
    void Kill_Officer(game::s_game&, game::id_leader officer) { Kill_Officer(officer); }
    void Give_Officer_XP(game::s_game&, game::id_player, game::id_leader, int16_t) {}
}

namespace NETMOX {
    void Russ_Change_Relations(
        game::s_game&, int16_t, game::id_player, game::id_player, int16_t, int16_t, int16_t) {
    }
}

namespace diplomac {
    void Change_Relations(game::s_game_state&, int16_t, game::id_player, game::id_player, int16_t, int16_t, int16_t) {}
}

namespace antarans {
    void __cdecl Kill_Antaran_Defensive_Ship(int16_t) {
    }

    void __cdecl Kill_Antaran_Offensive_Ship(int16_t) {
    }

    void Kill_Antaran_Defensive_Ship(game::s_game_state&, int16_t hull) { Kill_Antaran_Defensive_Ship(hull); }
    void Kill_Antaran_Offensive_Ship(game::s_game_state&, int16_t hull) { Kill_Antaran_Offensive_Ship(hull); }
}

namespace SHIPS {
    void Kill_Ship(game::s_game_state& world, s_ship_data& ship) {
        if (&ship == &test_ships::Rows(world)[0]) strategic_ship_killed = true;
    }


}

namespace BOMB {
    void Destroy_Colony(game::s_game&, game::id_colony, int32_t) {
    }
}

namespace game_random {
    uint32_t Random(game::s_game_state&, uint32_t) {
        return 1;
    }
}
