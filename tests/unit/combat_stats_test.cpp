#include "pch.h"
#include "../fixtures/ship_rows.h"
#include "../fixtures/colony_roster.h"
#include "../fixtures/game_state.h"
#include "../fixtures/planet_roster.h"

#include "doctest/doctest.h"
#include "game/aipower.h"
#include "game/cmbtdrw1.h"
#include "game/cmbtmov1.h"
#include "game/combat1.h"
#include "game/combat1_turn_order.h"
#include "game/combinit.h"

DOCTEST_TEST_CASE("tactical pass eligibility and victory read the supplied arena") {
    std::array<s_combat_data, 4> units{};
    auto context = std::make_unique<game::s_combat_context>();
    context->combat_data = units.data();
    context->combat_total_ship_count = units.size();
    context->attacking_faction = game::owner_slot{1};
    units[0].unit_status = 5;
    units[1].owner = units[3].owner = context->attacking_faction;
    units[2].owner = game::owner_slot{2};
    units[1].stasis_source_idx = COMBAT_SHIP_NONE;
    units[2].stasis_source_idx = 1;
    units[3].is_captured = 1;
    struct_::Set_Bit_Field(units[2].special_device_flags, SPECIAL_TIME_WARP_FACILITATOR);

    DOCTEST_CHECK(COMBAT1::Collect_Combat_Turn_Order(*context, context->attacking_faction, false, false) == 1);
    DOCTEST_CHECK(context->ship_turn_order[0] == 1);
    // Initiative includes stasis ships in the order for its later eligibility check.
    DOCTEST_CHECK(COMBAT1::Collect_Combat_Turn_Order(*context, context->attacking_faction, true, true) == 1);
    DOCTEST_CHECK(context->ship_turn_order[0] == 2);
    DOCTEST_CHECK(COMBAT1::Evaluate_Combat_Outcome(*context, true, 50).winner == 0);
    context->combat_turn = 51;
    DOCTEST_CHECK(COMBAT1::Evaluate_Combat_Outcome(*context, false, 50).winner == -1);
    units[2].unit_status = 5;
    DOCTEST_CHECK(COMBAT1::Evaluate_Combat_Outcome(*context, true, 50).winner == 1);
}

DOCTEST_TEST_CASE("separate tactical arenas quote moves and gate retreats independently") {
    std::array<s_combat_data, 3> units{};
    auto arena = std::make_unique<game::s_combat_context>();
    arena->combat_data = units.data();
    arena->combat_total_ship_count = units.size();
    units[0].unit_status = 5;
    auto& ship = units[1];
    auto& enemy = units[2];
    ship.owner = game::owner_slot{0};
    enemy.owner = game::owner_slot{1};
    ship.stasis_source_idx = enemy.stasis_source_idx = COMBAT_SHIP_NONE;
    ship.current_speed = 10;
    ship.is_retreating = 1;

    const auto base_cost = CMBTMOV1::Move_Cost(*arena, 1, 3, 0);
    struct_::Set_Bit_Field(ship.special_device_flags, SPECIAL_INERTIAL_NULLIFIER);
    DOCTEST_CHECK(CMBTMOV1::Move_Cost(*arena, 1, 3, 0) == 3);
    struct_::Set_Bit_Field(ship.special_device_damage_flags, SPECIAL_INERTIAL_NULLIFIER);
    DOCTEST_CHECK(CMBTMOV1::Move_Cost(*arena, 1, 3, 0) == base_cost);

    struct_::Set_Bit_Field(enemy.special_device_flags, SPECIAL_WARP_DISSIPATOR);
    DOCTEST_CHECK_FALSE(COMBAT1::Prepare_Pending_Retreat(*arena, 1, ship.owner, false, false));
    DOCTEST_CHECK(ship.is_retreating == 0);
    ship.is_retreating = 1;
    enemy.stasis_source_idx = 1;
    DOCTEST_CHECK_FALSE(COMBAT1::Prepare_Pending_Retreat(*arena, 1, ship.owner, false, true));
    DOCTEST_CHECK(ship.is_retreating == 1);
    DOCTEST_CHECK_FALSE(COMBAT1::Prepare_Pending_Retreat(*arena, 1, enemy.owner, false, false));
    DOCTEST_CHECK(ship.is_retreating == 1);
    DOCTEST_CHECK(COMBAT1::Prepare_Pending_Retreat(*arena, 1, ship.owner, false, false));
    DOCTEST_CHECK(ship.is_retreating == 1);
    ship.current_speed = 0;
    DOCTEST_CHECK_FALSE(COMBAT1::Prepare_Pending_Retreat(*arena, 1, ship.owner, false, false));
    DOCTEST_CHECK(ship.is_retreating == 0);
}

namespace {
    s_combat_data combat_data[MAX_COMBAT_SHIPS];
    s_missile missiles[MAX_COMBAT_FLYERS];
    void Bind_Combat_Buffers(game::s_combat_context& combat) {
        combat.combat_data = combat_data;
        combat.missile = missiles;
    }

    std::unique_ptr<game::s_combat_context> Make_Test_Combat() {
        auto combat = std::make_unique<game::s_combat_context>();
        Bind_Combat_Buffers(*combat);
        return combat;
    }

    int16_t last_interpolation_step;
    int16_t best_armor;
    int16_t best_bomb_weapon;
    int16_t best_point_defense_weapon;
    int16_t best_ship_shield;
    bool has_phase_shifter;
    bool has_sub_space_teleporter;
    bool has_energy_absorber;
    bool has_damper_field;
    bool has_hard_shields;
    int16_t planet_defenses;
    bool target_is_legal;
    bool weapon_in_range;
    bool sub_space_teleporter_enabled;
    int16_t teleporter_used;
    int16_t ship_center_offset_x;
    int16_t ship_center_offset_y;
    bool font_style_selected;
    uint8_t selected_font_color;
    uint8_t printed_count_color;
    uint8_t printed_label_color;
    std::string last_hotkey;
    int16_t next_hotkey_field;
    int16_t sent_net_id;
    uint16_t sent_packet_type;
    s_net_tactical_combat_message sent_tactical_message;
    int sent_message_count;
    struct s_draw_position {
        int16_t x;
        int16_t y;
    };
    std::vector<s_draw_position> drawn_positions;
    s_help_box* active_help_list;
    int16_t active_help_box_count;
    bool all_specials_set;
    char weapon_name[] = "Weapon";
    char weapon_name_plural[] = "Weapons";
} // namespace

namespace TEST_TRACTOR_POWER {
    void Reset_(game::s_combat_context& combat_state) {
        memset(combat_data, 0, sizeof(combat_data));

        combat_state.combat_total_ship_count = 2;

        s_combat_data* target = &combat_state.combat_data[0];
        target->owner = game::owner_slot{10};
        target->size_class = SHIP_SIZE_LARGE;
        target->ftl_type = DRIVE_NUCLEAR_DRIVE;
        target->combat_speed_base = 10;
        target->drive_current_hits = 10;
        target->drive_max_hits = 10;
        target->black_hole_source_idx = COMBAT_SHIP_NONE;
        target->stasis_source_idx = COMBAT_SHIP_NONE;

        s_combat_data* tractor = &combat_state.combat_data[1];
        tractor->special_cooldown = 0;
        tractor->stasis_source_idx = COMBAT_SHIP_NONE;
        tractor->weapons[0].weapon_id = WEAPON_TRACTOR_BEAM;
        tractor->weapons[0].count = 3;

        const uint8_t defaults[SHIP_SIZE_COUNT] = {1, 2, 3, 4, 5, 6};
        memcpy(COMBAT1::tractors_to_stop, defaults, sizeof(defaults));
    }

} // namespace TEST_TRACTOR_POWER

namespace TEST_EXPECTED_DAMAGE {
    void Reset_() {
        memset(combat_data, 0, sizeof(combat_data));
        memset(missiles, 0, sizeof(missiles));
        memset(TECHDATA::weapons, 0, sizeof(TECHDATA::weapons));
        memset(TECHDATA::shields, 0, sizeof(TECHDATA::shields));
        memset(MOX::ordnance_bonus, 0, sizeof(MOX::ordnance_bonus));
        memset(MOX::fighter_beam_type, 0, sizeof(MOX::fighter_beam_type));
        memset(MOX::fighter_bomb_type, 0, sizeof(MOX::fighter_bomb_type));
        has_energy_absorber = false;
        has_damper_field = false;
        has_hard_shields = false;
        planet_defenses = 0;
        target_is_legal = false;
        weapon_in_range = false;
        MOX::in_nebula_flag = 0;
        TECHDATA::hard_shields_damage_reduction = 3;
        CMBTFIRE::fighter_beam_no_plus_one = 0;
        CMBTFIRE::fighters_use_point_defense = 0;
        CMBTFIRE::planet_non_enveloping = 0;
        CMBTMIS::missile_defense = {0, 50, 30};
    }
} // namespace TEST_EXPECTED_DAMAGE

namespace TEST_MISSILE_BEARING {
    void Reset_(game::s_combat_context& combat_state) {
        memset(combat_data, 0, sizeof(combat_data));
        memset(missiles, 0, sizeof(missiles));
        memset(combat_state.combat_grid, 0, sizeof(combat_state.combat_grid));

        combat_state.cur_ship = 0;
        MOX::speedx2_flag = 0;
        MOX::net_flag = 0;
        combat_state.combat_grid[0][0] = 2000;

        combat_state.missile[0].type = WEAPON_NUCLEAR_MISSILE;
        combat_state.missile[0].source_unit_idx = 1;
        combat_state.missile[0].target_unit_idx = 0;
        combat_state.missile[0].x = 100;
        combat_state.missile[0].y = 50;
        combat_state.missile[0].travel_dist = 60;
        combat_state.missile[0].facing_dir = 3;
    }
} // namespace TEST_MISSILE_BEARING

DOCTEST_TEST_CASE("ship legality rejects coordinates outside the combat grid") {
    auto combat_storage = Make_Test_Combat();
    auto& combat = *combat_storage;
    const int16_t max_x = (combat.combat_grid_width - 1) * 20;
    const int16_t max_y = (combat.combat_grid_height - 1) * 20;
    memset(combat.combat_grid, 0, sizeof(combat.combat_grid));
    combat.combat_grid[0][0] = 2000;
    combat.combat_grid[combat.combat_grid_width - 1][combat.combat_grid_height - 1] = 2000;

    const auto& arena = combat;
    DOCTEST_CHECK(CMBTMOV1::Ship_In_Legal_Square(arena, 1, 0, 0, 0, 0) == 1);
    DOCTEST_CHECK(CMBTMOV1::Ship_In_Legal_Square(arena, 1, 20, 0, 20, 0) == 0);
    DOCTEST_CHECK(CMBTMOV1::Ship_In_Legal_Square(arena, 1, max_x, max_y, max_x, max_y) == 1);
    DOCTEST_CHECK(CMBTMOV1::Ship_In_Legal_Square(arena, 1, max_x, max_y, max_x, max_y - 1) == 0);
    DOCTEST_CHECK(CMBTMOV1::Ship_In_Legal_Square(arena, 1, max_x, 0, max_x - 1, 0) == 0);
    DOCTEST_CHECK(CMBTMOV1::Ship_In_Legal_Square(arena, 1, -20, 0, 0, 0) == 0);
    DOCTEST_CHECK(CMBTMOV1::Ship_In_Legal_Square(arena, 1, 0, -20, 0, 0) == 0);
}

DOCTEST_TEST_CASE("strict initiative reset uses only the supplied combat context") {
    auto combat_storage = Make_Test_Combat();
    auto& combat = *combat_storage;
    auto detached = std::make_unique<game::s_combat_context>();
    detached->strict_wait_stage = true;
    detached->strict_ship_waited[1] = true;
    detached->ship_turn_order[1] = 3;
    detached->combat_turn = 7;
    const test::s_saved_value stage{combat.strict_wait_stage};
    const test::s_saved_value order{combat.strict_initial_order[1]};
    combat.strict_wait_stage = true;
    combat.strict_initial_order[1] = 9;

    COMBAT1::Reset_Strict_Combat_Sequence(*detached);

    DOCTEST_CHECK_FALSE(detached->strict_wait_stage);
    DOCTEST_CHECK_FALSE(detached->strict_ship_waited[1]);
    DOCTEST_CHECK(detached->strict_initial_order[1] == 3);
    DOCTEST_CHECK(detached->combat_turn == 7);
    DOCTEST_CHECK(combat.strict_wait_stage);
    DOCTEST_CHECK(combat.strict_initial_order[1] == 9);
}

namespace TEST_STRICT_COMBAT_SEQUENCE {
    void Reset_(game::s_combat_context& combat_state, game::s_game_state& world) {
        memset(combat_data, 0, sizeof(combat_data));
        memset(missiles, 0, sizeof(missiles));
        world.players = ::player_roster::Make_Roster();
        auto ships = test_ships::Rows(world);
        ships.assign(MAX_COMBAT_SHIPS, s_ship_data{});
        ship_slots::Resize(world, 3);
        world.next_ship_id = 91003;
        memset(combat_state.ship_turn_order, -1, sizeof(combat_state.ship_turn_order));
        memset(combat_state.side_end_of_turn, 0, sizeof(combat_state.side_end_of_turn));

        world.player_count = 2;
        combat_state.cmbt_colony_id = game::NO_COLONY;
        combat_state.combat_total_ship_count = 4;
        combat_state.attacking_faction = game::owner_slot{0};
        combat_state.defending_faction = game::owner_slot{1};
        combat_state.cur_ship = -1;
        MOX::cur_ptr = -1;
        combat_state.combat_turn = 0;
        MOX::auto_combat_flag[0] = 0;
        MOX::auto_combat_flag[1] = 0;
        MOX::combat_init = 1;
        MOX::local_player = game::id_player{0};
        MOX::game_type = 0;
        MOX::take_control_flag = 0;
        COMBAT1::ship_initiative = 2;
        COMBAT1::wait_movement_cost = 0;
        COMBAT1::Reset_Combat_Side_Waits(combat_state);

        combat_state.combat_data[0].unit_status = 5;
        for (int16_t ship_idx = 1; ship_idx < 4; ++ship_idx) {
            s_combat_data* ship = &combat_state.combat_data[ship_idx];
            ship->owner = game::owner_slot{static_cast<int>(ship_idx == 2 ? 1 : 0)};
            const game::id_ship key{91000u + static_cast<uint32_t>(ship_idx - 1)};
            ships.Set_Key_At_Row(ship_idx - 1, key);
            ship->ship_id = key;
            ship->unit_status = 0;
            ship->stasis_source_idx = COMBAT_SHIP_NONE;
            ship->movement_left = 10;
            world.players[ship->owner.code].objectives = PLAYER_OBJECTIVE_HUMAN;
        }

        combat_state.combat_data[1].tac_val_attack = 30;
        combat_state.combat_data[2].tac_val_attack = 20;
        combat_state.combat_data[3].tac_val_attack = 10;
        combat_state.ship_turn_order[0] = 1;
        combat_state.ship_turn_order[1] = 2;
        combat_state.ship_turn_order[2] = 3;
        combat_state.ship_turn_order[3] = -10;
        COMBAT1::Reset_Strict_Combat_Sequence(combat_state);
    }

    void Set_Classic_(game::s_combat_context& combat_state) {
        COMBAT1::ship_initiative = 1;
        COMBAT1::Reset_Combat_Side_Waits(combat_state);
    }
} // namespace TEST_STRICT_COMBAT_SEQUENCE

namespace {
    struct s_sequence_fixture {
        std::unique_ptr<game::s_game> storage = std::make_unique<game::s_game>();
        game::s_game& owner = *storage;
        game::s_game_state& world = owner.world;

        s_sequence_fixture() {
            Bind_Combat_Buffers(owner.Combat());
            TEST_STRICT_COMBAT_SEQUENCE::Reset_(owner.Combat(), world);
        }
    };
}

namespace MOX {

    s_animation_header* screen_seg;
    s_animation_header* combat_map_planet_seg;
    int16_t ship_frame;
    s_settings settings;
    s_net_tactical_combat_message new_message;
    int16_t msl_impact_warning_flag;
    int16_t saved_msl_warn;
    int16_t order_info_flag;
    int16_t ship_status_display;
    s_help_box help_entry_list[50];
    int16_t cur_ptr;

    uint16_t combat_init;
    uint16_t missile_warning;
    int16_t auto_combat_flag[2];
    int16_t net_flag;
    int16_t speedx2_flag;
    int16_t auto_combat;
    int16_t take_control_flag;
    int16_t tactical_net_choice;
    int16_t cur_combat_x;
    int16_t cur_combat_y;
    int16_t in_nebula_flag;
    int16_t ordnance_bonus[15];
    int16_t fighter_beam_type[9];
    int16_t fighter_bomb_type[9];
} // namespace MOX

namespace fields {
    void __cdecl Set_Help_List(s_help_box* help_data, int16_t count) {
        active_help_list = help_data;
        active_help_box_count = count;
    }

    int16_t __cdecl Add_Hot_Key(const char* hotkey) {
        last_hotkey = hotkey;
        return next_hotkey_field;
    }
} // namespace fields

namespace game_random {
} // namespace game_random

namespace NETMOX {
    void __cdecl Net_Debug_Log(const char*, ...) {
    }

    int32_t Mox_Send_Message(game::s_game&, int16_t recipient_net_id, uint16_t msg_type, void* packet, uint32_t packet_len) {
        DOCTEST_REQUIRE(packet_len == sizeof(sent_tactical_message));
        sent_net_id = recipient_net_id;
        sent_packet_type = msg_type;
        memcpy(&sent_tactical_message, packet, sizeof(sent_tactical_message));
        sent_message_count++;
        return 1;
    }
} // namespace NETMOX

namespace TECHDATA {
    s_tech_armor_data armor[ARMOR_COUNT];
    s_tech_shield_data shields[SHIELD_COUNT];
    s_tech_specials_data specials[SPECIAL_COUNT];
    s_tech_weapon_data weapons[WEAPON_COUNT];
    s_tech_weapon_mod_data weapon_modifications[WEAPON_MOD_COUNT];
    uint8_t hard_shields_damage_reduction;
} // namespace TECHDATA

namespace COMBINIT {
    int16_t Combat_Planet_Size(game::s_combat_context& combat_state, const game::s_game_state& world) {
        if (combat_state.cmbt_colony_id == game::NO_COLONY) return PLANET_SIZE_MEDIUM;
        const auto planet = world.colonies.at(combat_state.cmbt_colony_id).planet_id;
        return world.planets.at(planet).size;
    }
    int16_t __cdecl Calc_Combat_Shield_Max(game::s_combat_context& combat_state, int16_t) {
        return 0;
    }

    bool Has_Operational_Combat_Special(const s_combat_data& unit, int16_t special_id) {
        return struct_::Read_Bit_Field(unit.special_device_flags, special_id) &&
            !struct_::Read_Bit_Field(unit.special_device_damage_flags, special_id);
    }

    int16_t __cdecl Does_Combat_Ship_Have_Special(
        game::s_combat_context& combat_state, int16_t ship_idx, int16_t special_idx) {
        if (special_idx == SPECIAL_ENERGY_ABSORBER) {
            return has_energy_absorber;
        }
        if (special_idx == SPECIAL_DAMPER_FIELD) {
            return has_damper_field;
        }
        if (special_idx == SPECIAL_HARD_SHIELDS) {
            return has_hard_shields;
        }
        if (special_idx == SPECIAL_PHASE_SHIFTER) {
            return has_phase_shifter;
        }
        if (special_idx == SPECIAL_SUB_SPACE_TELEPORTER) {
            return has_sub_space_teleporter;
        }
        if (special_idx == SPECIAL_TIME_WARP_FACILITATOR) {
            return Has_Operational_Combat_Special(combat_state.combat_data[ship_idx], special_idx);
        }
        return 0;
    }

    void __cdecl Ship_Center_Offsets(int16_t, int16_t* out_x, int16_t* out_y) {
        *out_x = ship_center_offset_x;
        *out_y = ship_center_offset_y;
    }

    void Ship_Center_Offsets(const game::s_game_state&, const game::s_combat_context&, int16_t i, int16_t* x, int16_t* y) {
        Ship_Center_Offsets(i, x, y);
    }
} // namespace COMBINIT

namespace CMBTMIS {
    game::owner_slot __cdecl Missile_Owner(game::s_combat_context& combat_state, int16_t missile_idx) {
        return combat_state.missile[missile_idx].owner.get();
    }

    int32_t Get_Missile_Hits(const game::s_game_state&, int16_t, game::owner_slot, uint16_t) {
        return 1;
    }

    int64_t Missile_Dcv(const game::s_game_state&, const game::s_combat_context&, int16_t, game::owner_slot) {
        return 0;
    }

    char Move_Missile(game::s_combat_context& combat_state, game::s_game&, int16_t missile_idx, int16_t, int16_t, int16_t) {
        s_missile* missile = &combat_state.missile[missile_idx];
        missile->x -= 2;
        missile->y -= 1;
        missile->travel_dist -= 2;
        missile->facing_dir = 9;
        return 0;
    }
} // namespace CMBTMIS

namespace CMBTFIR2 {
    int16_t __cdecl Being_Captured(game::s_combat_context& combat_state, int16_t) {
        return 0;
    }

    int32_t __cdecl Total_Internal_Space(game::s_combat_context& combat_state, int16_t) {
        return 0;
    }

    int16_t __cdecl Used_Teleporter(game::s_combat_context& combat_state, int16_t) {
        return teleporter_used;
    }

    void __cdecl Set_Combat_Ship_Done(game::s_combat_context& combat_state, int16_t ship_idx) {
        combat_state.combat_data[ship_idx].combat_status_flags |= 4;
    }

    int16_t __cdecl Combat_Ship_Done(game::s_combat_context& combat_state, int16_t ship_idx) {
        return (combat_state.combat_data[ship_idx].combat_status_flags & 4) != 0;
    }
} // namespace CMBTFIR2

namespace CMBTFIRE {
    s_mount_damage mount_dmg[HIGH_ENERGY_FOCUS_PRESENCE_COUNT] = {
        {50, 100, 150},
        {100, 150, 200},
    };

    int32_t Energy_Absorber_Blocked_Damage(int32_t damage) {
        return damage / 4;
    }

    int32_t Damper_Field_Remaining_Damage(int32_t damage) {
        return damage / 4;
    }

    int16_t Combat_Planet_Defenses(const game::s_game_state&, const game::s_combat_context&) {
        return planet_defenses;
    }

    int32_t __cdecl Ground_Defense_Structure(int16_t armor_bonus) {
        return ((int32_t)(armor_bonus + 100) *
                   ground_defense_armor_multiplier) /
            100;
    }

    bool Enveloping_Applies_To_Target(int16_t) {
        return true;
    }

    void __cdecl Get_Beam_Weapon_Modifiers(
        game::s_combat_context& combat_state, int16_t,
        int16_t,
        uint16_t,
        int16_t,
        int32_t* hit_bonus_out,
        int32_t* damage_bonus_out) {
        *hit_bonus_out = 0;
        *damage_bonus_out = 100;
    }

    int8_t __cdecl Special_Is_Turned_On(game::s_combat_context& combat_state, int16_t, int16_t) {
        return sub_space_teleporter_enabled;
    }

    int16_t Weapon_In_Range(game::s_combat_context& combat_state, const game::s_game_state&, int16_t, int16_t, int16_t, int16_t, int16_t) {
        return weapon_in_range;
    }

    int16_t __cdecl Target_Is_Legal_For_Weapon(game::s_combat_context& combat_state, int16_t, uint16_t, int16_t, int16_t) {
        return target_is_legal;
    }

    int16_t __cdecl Is_Combat_Ship_Dead(game::s_combat_context& combat_state, int16_t ship_idx) {
        return combat_state.combat_data[ship_idx].unit_status == 5;
    }
} // namespace CMBTFIRE

namespace INITSHIP {
    int16_t Best_Armor(const game::s_game_state&, game::owner_slot) {
        return best_armor;
    }

    int16_t __cdecl Best_Bomb_Weapon(game::owner_slot) {
        return best_bomb_weapon;
    }

    int16_t Best_Bomb_Weapon(const game::s_game_state&, int16_t, game::owner_slot owner) {
        return Best_Bomb_Weapon(owner);
    }

    int16_t __cdecl Best_Beam_Weapon(game::owner_slot, uint16_t) {
        return WEAPON_LASER_CANNON;
    }

    int16_t Best_Beam_Weapon(const game::s_game_state&, game::owner_slot owner, uint16_t mods) {
        return Best_Beam_Weapon(owner, mods);
    }

    int16_t __cdecl Best_Missile_Weapon_NT(game::owner_slot) {
        return WEAPON_NUCLEAR_MISSILE;
    }

    int16_t Best_Missile_Weapon_NT(const game::s_game_state&, game::owner_slot owner) {
        return Best_Missile_Weapon_NT(owner);
    }

    int16_t Best_Point_Defense_Weapon(game::owner_slot) {
        return best_point_defense_weapon;
    }

    int16_t Best_Point_Defense_Weapon(const game::s_game_state&, game::owner_slot owner) {
        return Best_Point_Defense_Weapon(owner);
    }

    int16_t Best_Ship_Shield(const game::s_game_state&, game::owner_slot) {
        return best_ship_shield;
    }

} // namespace INITSHIP

namespace DESIGN {
    int32_t Weapon_Space(const game::s_game_state&,
        game::owner_slot, int16_t, int16_t quantity, int16_t, int16_t, int16_t) {
        return quantity;
    }
} // namespace DESIGN

namespace GEO {
    int32_t __cdecl Actual_Expected_Damage(
        int32_t min_damage,
        int32_t,
        int32_t,
        int64_t,
        int32_t points_blocked) {
        return min_damage - points_blocked;
    }
} // namespace GEO

namespace graphics {
    void __cdecl Dot(int16_t x, int16_t y, uint8_t) {
        drawn_positions.push_back({x, y});
    }

    void __cdecl Interlaced_Fill(int16_t, int16_t, int16_t, int16_t, int16_t, int16_t) {
    }
} // namespace graphics

namespace animate {
    void __cdecl Draw(int16_t x, int16_t y, s_animation_header*) {
        drawn_positions.push_back({x, y});
    }
} // namespace animate

namespace allocate {
    void __cdecl Push_Block(void*) {
    }

    void* __cdecl Allocate_Next_Block(void*, uint32_t size) {
        static uint8_t bitmap[400];
        DOCTEST_REQUIRE(size <= sizeof(bitmap));
        return bitmap;
    }

    void __cdecl Pop_Block(void*) {
    }
} // namespace allocate

namespace bitmap {
    void __cdecl Draw_Picture_To_Bitmap(s_animation_header*, s_animation_header*) {
    }
} // namespace bitmap

namespace replace {
    void __cdecl Replace_Color(s_animation_header*, int16_t, uint8_t) {
    }
} // namespace replace

namespace fonts {
    void __cdecl Set_Font_Style_Shadow_Down(int16_t, const s_colors* colors) {
        font_style_selected = colors != nullptr;
        selected_font_color = colors != nullptr ? colors->colors[0] : 0;
    }

    void __cdecl Set_Outline_Color(uint16_t, uint16_t) {
    }

    void __cdecl Set_Font_Spacing(int16_t) {
    }

    void __cdecl Print_Integer_Right(int16_t, int16_t, int32_t) {
        printed_count_color = selected_font_color;
    }

    void __cdecl Print(int16_t, int16_t, const char*) {
        printed_label_color = selected_font_color;
    }
} // namespace fonts

namespace KEN {
    void Ken_Get_Text_Message(game::s_game&, int32_t, char* buffer, int16_t buffer_size) {
        if (buffer_size > 0) {
            buffer[0] = '\0';
        }
    }
} // namespace KEN

namespace struct_ {
    int16_t __cdecl Test_Bit_Field(void*, uint16_t) {
        return all_specials_set ? 1 : 0;
    }

    void __cdecl Copy_Structure(void* dest, void* src, uint32_t size) {
        memcpy(dest, src, size);
    }

    void __cdecl Set_Bit_Field(void* field, uint16_t bit) {
        ((uint8_t*)field)[bit / 8] |= (uint8_t)(1 << (bit % 8));
    }

    void __cdecl Clear_Bit_Field(void* field, uint16_t bit) {
        ((uint8_t*)field)[bit / 8] &= (uint8_t) ~(1 << (bit % 8));
    }

    void __cdecl Clear_Structure(void* dest, uint32_t size) {
        memset(dest, 0, size);
    }
} // namespace struct_

namespace angle {
    int16_t __cdecl Get_Angle(int32_t, int32_t) {
        return 0;
    }
} // namespace angle

namespace special {
    int16_t __cdecl Range(int16_t x1, int16_t y1, int16_t x2, int16_t y2) {
        const int16_t dx = abs(x2 - x1);
        const int16_t dy = abs(y2 - y1);
        return dx > dy ? dx + dy / 2 : dy + dx / 2;
    }

    void __cdecl Absolute_Interpolate_Line(
        int16_t* x_ptr,
        int16_t* y_ptr,
        int16_t,
        int16_t,
        int16_t x2,
        int16_t y2,
        int16_t step) {
        last_interpolation_step = step;
        *x_ptr = x2;
        *y_ptr = y2;
    }
} // namespace special

DOCTEST_TEST_CASE("fighter garrison AI strength is independent of tactical slot count") {
    game::s_game_state world;
    auto& player = world.players[0];
    memset(&MOX::settings, 0, sizeof(MOX::settings));
    memset(TECHDATA::shields, 0, sizeof(TECHDATA::shields));
    memset(TECHDATA::weapons, 0, sizeof(TECHDATA::weapons));

    best_bomb_weapon = WEAPON_BOMBER;
    best_point_defense_weapon = WEAPON_INTERCEPTOR;
    best_ship_shield = 0;
    TECHDATA::weapons[best_point_defense_weapon].max_damage = 10;

    COMBINIT::ground_defense.garrison_interceptors = 5;
    COMBINIT::ground_defense.garrison_bombers = 3;
    COMBINIT::ground_defense.garrison_heavy_fighters = 2;

    struct s_case {
        bool bomber_bays;
        bool heavy_fighter_bays;
        uint16_t expected_strength;
    };
    const s_case cases[] = {
        {false, false, 100},
        {true, false, 60},
        {true, true, 40},
    };

    for (const s_case& test_case : cases) {
        player.tech_applications[TECH_APP_BOMBER_BAYS] =
            test_case.bomber_bays ? TECH_RESEARCH_STATUS_RESEARCHED : 0;
        player.tech_applications[TECH_APP_HEAVY_FIGHTER_BAYS] =
            test_case.heavy_fighter_bays ? TECH_RESEARCH_STATUS_RESEARCHED : 0;

        for (uint8_t slot_count = 1; slot_count <= 3; ++slot_count) {
            COMBINIT::ground_defense.garrison_slots = slot_count;
            DOCTEST_CHECK(AIPOWER::Fighter_Garrison_Strength(world, MOX::settings.strategic_combat_flag, game::id_player{0}, game::id_player{1}) ==
                test_case.expected_strength);
        }
    }

    COMBINIT::ground_defense.garrison_slots = 2;
}

DOCTEST_TEST_CASE("Stellar Converter AI strength is independent of tactical amount") {
    game::s_game_state world;
    test_colonies::Reset(world, 1);
    COMBINIT::ground_defense.stellar_amount = 2;
    test_colonies::Record(0, world).buildings[BUILDING_STELLAR_CONVERTER] = 1;

    MOX::settings.strategic_combat_flag = 1;
    DOCTEST_CHECK(AIPOWER::Colony_Ground_Strength_Vs_Player(world, MOX::settings.strategic_combat_flag, game::id_colony{0}, game::id_player{1}) == 200);

    MOX::settings.strategic_combat_flag = 0;
    DOCTEST_CHECK(AIPOWER::Colony_Ground_Strength_Vs_Player(world, MOX::settings.strategic_combat_flag, game::id_colony{0}, game::id_player{1}) == 500);

    COMBINIT::ground_defense.stellar_amount = 1;
}

DOCTEST_TEST_CASE("effective weapon damage zero-extends tactical weapon counts") {
    auto combat_storage = Make_Test_Combat();
    auto& combat = *combat_storage;
    memset(combat_data, 0, sizeof(combat_data));

    const uint8_t counts[] = {127, 128, 255};
    for (uint8_t count : counts) {
        combat.combat_data[0].weapons[0].count = count;
        DOCTEST_CHECK(CMBTAI::Get_Effective_Weapon_Damage(combat, 0, 0) == count);
    }
}

DOCTEST_TEST_CASE("ground defense AI hits retain the full configured structure value") {
    auto combat_storage = Make_Test_Combat();
    auto& combat = *combat_storage;
    game::s_game_state world;
    memset(combat_data, 0, sizeof(combat_data));
    memset(TECHDATA::armor, 0, sizeof(TECHDATA::armor));

    best_armor = 0;
    combat.combat_data[0].owner = game::owner_slot{0};
    TECHDATA::armor[best_armor].ships_bonus = 900;
    CMBTFIRE::ground_defense_armor_multiplier = 10000;

    planet_defenses = 1;
    DOCTEST_CHECK(CMBTAI::Get_Total_Hits(combat, world, 0) == 100000);

    planet_defenses = 0x0F;
    DOCTEST_CHECK(CMBTAI::Get_Total_Hits(combat, world, 0) == 400000);

    CMBTFIRE::ground_defense_armor_multiplier = 100;
    planet_defenses = 0;
}

DOCTEST_TEST_CASE("weapon HUD colors the count separately from the label") {
    game::s_game owner;
    Bind_Combat_Buffers(owner.Combat());
    memset(combat_data, 0, sizeof(combat_data));
    memset(TECHDATA::weapons, 0, sizeof(TECHDATA::weapons));

    owner.Combat().combat_total_ship_count = 2;
    owner.Combat().cur_ship = 0;
    MOX::auto_combat = 0;
    MOX::take_control_flag = 0;
    owner.Combat().combat_data[0].owner = game::owner_slot{0};
    owner.world.players[0].objectives = PLAYER_OBJECTIVE_HUMAN;

    s_combat_weapon_slot* slot = &owner.Combat().combat_data[0].weapons[0];
    slot->weapon_id = WEAPON_LASER_CANNON;
    slot->count = 1;
    slot->arc = WEAPON_FIRING_ARC_ALL_SECTORS;
    TECHDATA::weapons[slot->weapon_id].name = weapon_name;
    TECHDATA::weapons[slot->weapon_id].name_plural = weapon_name_plural;
    target_is_legal = true;
    weapon_in_range = true;

    constexpr uint8_t normal = 0x50;
    constexpr uint8_t highlighted = 0x53;
    constexpr uint8_t yellow = 0xdf;
    constexpr uint8_t red = 0x48;
    const struct {
        const char* description;
        uint8_t weapon_type;
        int8_t active;
        uint8_t shots_left;
        int16_t ammo;
        int16_t target;
        uint8_t count_color;
        uint8_t label_color;
    } cases[] = {
        {"ready", WEAPON_TYPE_BEAM, 1, 1, 0, -1, normal, normal},
        {"spent", WEAPON_TYPE_BEAM, 1, 0, 0, -1, yellow, normal},
        {"spent with valid target", WEAPON_TYPE_BEAM, 1, 0, 0, 1, yellow, highlighted},
        {"out of ammo", WEAPON_TYPE_MISSILE, 1, 1, 0, -1, yellow, normal},
        {"recharging", WEAPON_TYPE_TORPEDO, 1, 1, 1, -1, yellow, normal},
        {"inactive", WEAPON_TYPE_BEAM, 0, 0, 0, -1, yellow, yellow},
        {"disabled and spent", WEAPON_TYPE_BEAM, -1, 0, 0, -1, red, red},
    };

    for (const auto& test_case : cases) {
        DOCTEST_INFO(std::string(test_case.description));
        TECHDATA::weapons[slot->weapon_id].type = test_case.weapon_type;
        slot->active = test_case.active;
        slot->shots_left = test_case.shots_left;
        slot->ammo = test_case.ammo;
        printed_count_color = 0;
        printed_label_color = 0;

        CMBTDRW1::Draw_Weapon_Status_Display(owner, test_case.target, -1);

        DOCTEST_CHECK(printed_count_color == test_case.count_color);
        DOCTEST_CHECK(printed_label_color == test_case.label_color);
    }

    target_is_legal = false;
    weapon_in_range = false;
}

DOCTEST_TEST_CASE("weapon status is empty without a selected ship") {
    game::s_game owner;
    Bind_Combat_Buffers(owner.Combat());
    owner.Combat().combat_total_ship_count = 1;
    for (int16_t cur_ship : {-1, 1}) {
        owner.Combat().cur_ship = cur_ship;
        font_style_selected = false;
        CMBTDRW1::Draw_Weapon_Status_Display(owner, -1, -1);
        DOCTEST_CHECK_FALSE(font_style_selected);
    }
}

DOCTEST_TEST_CASE("tactical planets use size-specific draw offsets") {
    auto combat_storage = Make_Test_Combat();
    auto& combat = *combat_storage;
    game::s_game_state world;
    struct s_planet_draw_offset_case {
        int8_t size;
        int16_t x;
        int16_t y;
    };

    const s_planet_draw_offset_case cases[] = {
        {PLANET_SIZE_TINY, 2, 2},
        {PLANET_SIZE_SMALL, 0, 1},
        {PLANET_SIZE_MEDIUM, 7, 7},
        {PLANET_SIZE_LARGE, 4, 4},
        {PLANET_SIZE_HUGE, 6, 6},
    };

    combat.cmbt_colony_id = game::id_colony{0};
    test_colonies::Record(0, world).planet_id = game::id_planet{0};

    for (const s_planet_draw_offset_case test_case : cases) {
        test_planets::Record(0, world).size = test_case.size;

        int16_t x = -1;
        int16_t y = -1;
        CMBTDRW1::Get_Draw_Ship_Offsets(combat, world, 0, &x, &y);

        DOCTEST_CHECK(x == test_case.x);
        DOCTEST_CHECK(y == test_case.y);
    }

    combat.cmbt_colony_id = game::NO_COLONY;
    int16_t x = -1;
    int16_t y = -1;
    CMBTDRW1::Get_Draw_Ship_Offsets(combat, world, 0, &x, &y);

    DOCTEST_CHECK(x == 7);
    DOCTEST_CHECK(y == 7);
}

DOCTEST_TEST_CASE("combat help hides ship-specific entries without a current ship") {
    auto combat_storage = Make_Test_Combat();
    auto& combat = *combat_storage;
    MOX::order_info_flag = 0;
    MOX::ship_status_display = 0;
    MOX::missile_warning = 0;
    combat.combat_total_ship_count = 2;

    for (int16_t cur_ship : {-1, 2}) {
        combat.cur_ship = cur_ship;
        memset(MOX::help_entry_list, 0, sizeof(MOX::help_entry_list));
        active_help_list = nullptr;
        COMBAT1::Set_Combat_Help_Fields(combat);
        DOCTEST_CHECK(active_help_list == MOX::help_entry_list);
        DOCTEST_CHECK(active_help_box_count == 18);
        for (int j = 0; j < 8; ++j) {
            DOCTEST_CHECK(MOX::help_entry_list[9 + j].help_id == -1);
        }
    }

    MOX::ship_status_display = 1;
    combat.cur_ship = -1;
    COMBAT1::Set_Combat_Help_Fields(combat);
    for (int j = 0; j < 8; ++j) {
        DOCTEST_CHECK(MOX::help_entry_list[9 + j].help_id == -1);
    }
}

DOCTEST_TEST_CASE("combat special help is limited to eight visible rows") {
    auto combat_storage = Make_Test_Combat();
    auto& combat = *combat_storage;
    MOX::order_info_flag = 1;
    MOX::ship_status_display = 1;
    combat.combat_total_ship_count = 1;
    combat.cur_ship = 0;
    all_specials_set = true;
    for (int j = 0; j < 8; ++j) {
        TECHDATA::specials[j].tech_app_id = 100 + j;
    }
    memset(MOX::help_entry_list, 0, sizeof(MOX::help_entry_list));
    COMBAT1::Set_Combat_Help_Fields(combat);
    for (int j = 0; j < 8; ++j) {
        DOCTEST_CHECK(MOX::help_entry_list[10 + j].help_id == 100 + j);
    }
    DOCTEST_CHECK(MOX::help_entry_list[18].help_id == 0x275);
    DOCTEST_CHECK(active_help_box_count == 19);
    all_specials_set = false;
}

DOCTEST_TEST_CASE("auto combat disable packet tolerates no selected ship") {
    auto combat_storage = Make_Test_Combat();
    auto& combat = *combat_storage;
    combat.combat_total_ship_count = 2;
    combat.cur_ship = -1;
    MOX::auto_combat = 1;
    MOX::auto_combat_flag[0] = 1;
    s_net_tactical_combat_message message = {};
    message.viewport_x = 0;
    CMBTMOV1::Tactical_Combat_Receive_Message(combat, 0, TACTICAL_NET_PACKET_AUTO_COMBAT_DISABLED, sizeof(message), &message);
    DOCTEST_CHECK(MOX::auto_combat_flag[0] == 0);
    DOCTEST_CHECK(MOX::auto_combat == 1);

    MOX::auto_combat_flag[0] = 1;
    message.viewport_x = -1;
    CMBTMOV1::Tactical_Combat_Receive_Message(combat, 0, TACTICAL_NET_PACKET_AUTO_COMBAT_DISABLED, sizeof(message), &message);
    message.viewport_x = 2;
    CMBTMOV1::Tactical_Combat_Receive_Message(combat, 0, TACTICAL_NET_PACKET_AUTO_COMBAT_DISABLED, sizeof(message), &message);
    DOCTEST_CHECK(MOX::auto_combat_flag[0] == 1);

    message.viewport_x = 0;
    combat.cur_ship = 1;
    combat.attacking_faction = game::owner_slot{0};
    combat.combat_data[1].owner = game::owner_slot{0};
    CMBTMOV1::Tactical_Combat_Receive_Message(combat, 0, TACTICAL_NET_PACKET_AUTO_COMBAT_DISABLED, sizeof(message), &message);
    DOCTEST_CHECK(MOX::auto_combat == 0);
}

DOCTEST_TEST_CASE("tactical actions reject truncated and out-of-range input before queuing") {
    auto combat_storage = Make_Test_Combat();
    auto& combat = *combat_storage;
    combat.combat_total_ship_count = 2;
    const auto send = [&combat](int16_t code, int16_t arg1, int16_t arg2, int32_t size = sizeof(s_net_tactical_combat_message)) {
        s_net_tactical_combat_message message = {};
        message.message_code = code;
        message.arg1 = arg1;
        message.arg2 = arg2;
        MOX::new_message = {};
        MOX::tactical_net_choice = 0;
        CMBTMOV1::Tactical_Combat_Receive_Message(combat, 0, TACTICAL_NET_PACKET_ACTION, size, &message);
        return MOX::tactical_net_choice;
    };
    DOCTEST_CHECK(send(TACTICAL_NET_MSG_SELECT_SHIP, 1, 0, 2) == 0);
    DOCTEST_CHECK(send(TACTICAL_NET_MSG_SELECT_SHIP, -1, 0) == 0);
    DOCTEST_CHECK(send(TACTICAL_NET_MSG_SELECT_SHIP, 2, 0) == 0);
    DOCTEST_CHECK(send(TACTICAL_NET_MSG_REMOVE_STASIS, 30000, 0) == 0);
    DOCTEST_CHECK(send(TACTICAL_NET_MSG_BOARDING_ACTION, 2, 5) == 0);
    DOCTEST_CHECK(send(TACTICAL_NET_MSG_TOGGLE_WEAPON, 8, 0) == 0);
    DOCTEST_CHECK(send(TACTICAL_NET_MSG_FIRE_WEAPON, 2, 0) == 0);
    DOCTEST_CHECK(send(TACTICAL_NET_MSG_FIRE_WEAPON, MAX_COMBAT_FLYERS, 1) == 0);
    DOCTEST_CHECK(send(TACTICAL_NET_MSG_MOVE_SHIP, combat.combat_grid_width, 0) == 0);
    DOCTEST_CHECK(send(TACTICAL_NET_MSG_MOVE_SHIP, 0, combat.combat_grid_height) == 0);
    DOCTEST_CHECK(send(9999, 0, 0) == 0);
    DOCTEST_CHECK(send(TACTICAL_NET_MSG_SELECT_SHIP, 1, 0) == TACTICAL_NET_MSG_SELECT_SHIP);
    DOCTEST_CHECK(send(TACTICAL_NET_MSG_TOGGLE_WEAPON, 7, 0) == TACTICAL_NET_MSG_TOGGLE_WEAPON);
    DOCTEST_CHECK(send(TACTICAL_NET_MSG_FIRE_WEAPON, MAX_COMBAT_FLYERS - 1, 1) == TACTICAL_NET_MSG_FIRE_WEAPON);
    DOCTEST_CHECK(send(TACTICAL_NET_MSG_MOVE_SHIP, combat.combat_grid_width - 1, combat.combat_grid_height - 1) == TACTICAL_NET_MSG_MOVE_SHIP);
    DOCTEST_CHECK(send(TACTICAL_NET_MSG_SHIP_DONE, 0, 0) == TACTICAL_NET_MSG_SHIP_DONE);
}

DOCTEST_TEST_CASE("each game owns its tactical combat state and arena binding") {
    auto first = std::make_unique<game::s_game>();
    auto second = std::make_unique<game::s_game>();
    std::array<s_combat_data, 2> first_units{}, second_units{};
    auto& first_combat = first->Combat();
    auto& second_combat = second->Combat();
    first_combat.combat_data = first_units.data();
    second_combat.combat_data = second_units.data();
    first_combat.ship_turn_order[0] = 1;
    second_combat.ship_turn_order[0] = 2;
    second_combat.strict_wait_stage = true;

    COMBAT1::Reset_Strict_Combat_Sequence(first_combat);
    first_combat.Unbind_Arena();

    DOCTEST_CHECK(first_combat.strict_initial_order[0] == 1);
    DOCTEST_CHECK(first_combat.combat_data == nullptr);
    DOCTEST_CHECK(second_combat.combat_data == second_units.data());
    DOCTEST_CHECK(second_combat.ship_turn_order[0] == 2);
    DOCTEST_CHECK(second_combat.strict_wait_stage);
}

DOCTEST_TEST_CASE("current ship blip is skipped without a current ship") {
    auto combat_storage = Make_Test_Combat();
    auto& combat = *combat_storage;
    const game::s_game_state world;
    combat.combat_total_ship_count = 2;
    for (int16_t cur_ship : {-1, 2}) {
        combat.cur_ship = cur_ship;
        drawn_positions.clear();
        CMBTDRW1::Draw_Current_Ship_Blip(combat, world);
        DOCTEST_CHECK(drawn_positions.empty());
    }
}

DOCTEST_TEST_CASE("current ship minimap pulse matches static blips on classic and expanded grids") {
    auto combat_storage = Make_Test_Combat();
    auto& combat = *combat_storage;
    game::s_game_state world;
    memset(combat_data, 0, sizeof(combat_data));
    memset(missiles, 0, sizeof(missiles));
    combat.cmbt_colony_id = game::NO_COLONY;
    combat.combat_total_ship_count = 2;
    combat.cur_ship = 1;
    combat.attacking_faction = game::owner_slot{0};
    combat.combat_data[1].owner = game::owner_slot{0};
    combat.combat_data[1].x = 40;
    const int16_t saved_height = combat.combat_grid_height;
    const int16_t heights[] = {ORIGINAL_COMBAT_GRID_HEIGHT, 69, 136, MAX_COMBAT_GRID_HEIGHT};

    for (int16_t height : heights) {
        combat.combat_grid_height = height;
        const int16_t rows[] = {0, 1, static_cast<int16_t>(height / 2), static_cast<int16_t>(height - 1)};
        for (int16_t y : rows) {
            combat.combat_data[1].y = y;
            const int16_t expected_y = 364 + y * 102 / height;
            for (int8_t size = 0; size < SHIP_SIZE_COUNT; ++size) {
                combat.combat_data[1].size_class = size;
                drawn_positions.clear();
                CMBTDRW1::Draw_Reduced_Combat_Map(combat, world);
                DOCTEST_REQUIRE_FALSE(drawn_positions.empty());
                const s_draw_position static_position = drawn_positions.front();
                DOCTEST_CHECK(static_position.x == 560);
                DOCTEST_CHECK(static_position.y == expected_y);

                for (int16_t frame = 0; frame < 8; frame += 2) {
                    MOX::ship_frame = frame;
                    drawn_positions.clear();
                    CMBTDRW1::Draw_Current_Ship_Blip(combat, world);
                    DOCTEST_REQUIRE_FALSE(drawn_positions.empty());
                    DOCTEST_CHECK(drawn_positions.front().x == static_position.x);
                    DOCTEST_CHECK(drawn_positions.front().y == static_position.y);
                    DOCTEST_CHECK(drawn_positions.front().y >= 364);
                    DOCTEST_CHECK(drawn_positions.front().y < 466);
                }
            }
        }
    }
    combat.combat_grid_height = saved_height;
}

DOCTEST_TEST_CASE("current planet minimap pulse matches static planet markers") {
    auto combat_storage = Make_Test_Combat();
    auto& combat = *combat_storage;
    game::s_game_state world;
    memset(combat_data, 0, sizeof(combat_data));
    memset(missiles, 0, sizeof(missiles));
    combat.cmbt_colony_id = game::id_colony{0};
    test_colonies::Record(0, world).planet_id = game::id_planet{0};
    combat.combat_total_ship_count = 1;
    combat.cur_ship = 0;
    MOX::ship_frame = 2;
    combat.combat_data[0].x = 40;
    const int16_t saved_height = combat.combat_grid_height;
    const int16_t heights[] = {ORIGINAL_COMBAT_GRID_HEIGHT, MAX_COMBAT_GRID_HEIGHT};

    for (int16_t height : heights) {
        combat.combat_grid_height = height;
        combat.combat_data[0].y = height / 2;
        for (int8_t size = PLANET_SIZE_TINY; size < PLANET_SIZE_COUNT; ++size) {
            test_planets::Record(0, world).size = size;
            drawn_positions.clear();
            CMBTDRW1::Draw_Reduced_Combat_Map(combat, world);
            DOCTEST_REQUIRE_FALSE(drawn_positions.empty());
            const s_draw_position static_position = drawn_positions.front();
            DOCTEST_CHECK(static_position.x == 560 + (size == PLANET_SIZE_TINY ? 0 : size - 7));
            DOCTEST_CHECK(static_position.y == 415 + (size == PLANET_SIZE_TINY ? 0 : size - 7));

            drawn_positions.clear();
            CMBTDRW1::Draw_Current_Ship_Blip(combat, world);
            DOCTEST_REQUIRE_FALSE(drawn_positions.empty());
            DOCTEST_CHECK(drawn_positions.front().x == static_position.x);
            DOCTEST_CHECK(drawn_positions.front().y == static_position.y);
        }
    }
    combat.combat_grid_height = saved_height;
    combat.cmbt_colony_id = game::NO_COLONY;
}

DOCTEST_TEST_CASE("high-slot flyers use the expanded minimap scale") {
    auto combat_storage = Make_Test_Combat();
    auto& combat = *combat_storage;
    game::s_game_state world;
    memset(missiles, 0, sizeof(missiles));
    combat.cmbt_colony_id = game::NO_COLONY;
    combat.combat_total_ship_count = 0;
    const int16_t saved_height = combat.combat_grid_height;
    combat.combat_grid_height = MAX_COMBAT_GRID_HEIGHT;
    s_missile* missile = &combat.missile[MAX_COMBAT_FLYERS - 1];
    missile->type = WEAPON_NUCLEAR_MISSILE;
    missile->x = 40 * 20 + 8;
    missile->y = (MAX_COMBAT_GRID_HEIGHT - 1) * 20 + 8;

    drawn_positions.clear();
    CMBTDRW1::Draw_Reduced_Combat_Map(combat, world);
    DOCTEST_REQUIRE(drawn_positions.size() == 1);
    DOCTEST_CHECK(drawn_positions.front().x == 560);
    DOCTEST_CHECK(drawn_positions.front().y == 465);

    memset(missiles, 0, sizeof(missiles));
    combat.combat_grid_height = saved_height;
}

DOCTEST_TEST_CASE("interactive speed loss preserves movement already spent") {
    int16_t reserve = 0;

    int16_t movement = COMBAT1::Adjust_Movement_After_Speed_Change(
        10, 4, 10, 7, &reserve);

    DOCTEST_CHECK(movement == 1);
    DOCTEST_CHECK(reserve == 6);

    movement = COMBAT1::Adjust_Movement_After_Speed_Change(
        4, 10, 10, movement, &reserve);

    DOCTEST_CHECK(movement == 7);
    DOCTEST_CHECK(reserve == 0);
}

DOCTEST_TEST_CASE("interactive immobilization never makes movement negative") {
    int16_t reserve = 0;

    int16_t movement = COMBAT1::Adjust_Movement_After_Speed_Change(
        10, 0, 10, 3, &reserve);

    DOCTEST_CHECK(movement == 0);
    DOCTEST_CHECK(reserve == 3);

    movement = COMBAT1::Adjust_Movement_After_Speed_Change(
        0, 10, 10, movement, &reserve);

    DOCTEST_CHECK(movement == 3);
    DOCTEST_CHECK(reserve == 0);
}

DOCTEST_TEST_CASE_FIXTURE(s_sequence_fixture, "strict combat sequencing reverses the waited ship order") {

    DOCTEST_CHECK(COMBAT1::Select_Next_Strict_Ship(owner.Combat(), world, COMBAT_SHIP_ACTION_NONE) == 0);
    DOCTEST_CHECK(owner.Combat().cur_ship == 1);
    DOCTEST_CHECK(COMBAT1::Select_Next_Strict_Ship(owner.Combat(), world, COMBAT_SHIP_ACTION_WAIT) == 0);
    DOCTEST_CHECK(owner.Combat().cur_ship == 2);
    DOCTEST_CHECK(COMBAT1::Select_Next_Strict_Ship(owner.Combat(), world, COMBAT_SHIP_ACTION_WAIT) == 0);
    DOCTEST_CHECK(owner.Combat().cur_ship == 3);
    DOCTEST_CHECK(COMBAT1::Select_Next_Strict_Ship(owner.Combat(), world, COMBAT_SHIP_ACTION_WAIT) == 0);
    DOCTEST_CHECK(owner.Combat().cur_ship == 3);
    DOCTEST_CHECK(COMBAT1::Select_Next_Strict_Ship(owner.Combat(), world, COMBAT_SHIP_ACTION_WAIT) == 0);
    DOCTEST_CHECK(owner.Combat().cur_ship == 2);
    DOCTEST_CHECK(COMBAT1::Select_Next_Strict_Ship(owner.Combat(), world, COMBAT_SHIP_ACTION_DONE) == 0);
    DOCTEST_CHECK(owner.Combat().cur_ship == 1);
    DOCTEST_CHECK(COMBAT1::Select_Next_Strict_Ship(owner.Combat(), world, COMBAT_SHIP_ACTION_DONE) == 1);
}

DOCTEST_TEST_CASE_FIXTURE(s_sequence_fixture, "ship selection clears a lingering missile warning") {
    MOX::missile_warning = 1;

    DOCTEST_REQUIRE(COMBAT1::Select_Next_Strict_Ship(owner.Combat(), world,
                        COMBAT_SHIP_ACTION_NONE) == 0);
    DOCTEST_CHECK(MOX::missile_warning == 0);

    TEST_STRICT_COMBAT_SEQUENCE::Reset_(owner.Combat(), world);
    TEST_STRICT_COMBAT_SEQUENCE::Set_Classic_(owner.Combat());
    MOX::missile_warning = 1;

    DOCTEST_REQUIRE(COMBAT1::Select_Next_Classic_Ship(owner.Combat(), world,
                        COMBAT_SHIP_ACTION_NONE) == 0);
    DOCTEST_CHECK(MOX::missile_warning == 0);
}

DOCTEST_TEST_CASE_FIXTURE(s_sequence_fixture, "initiative turn order retains stasis ships for later release") {
    owner.Combat().combat_data[3].stasis_source_idx = 1;

    DOCTEST_CHECK(COMBAT1::Combat_Ship_Participates_In_Turn_Order(owner.Combat(), 3, false));
    DOCTEST_CHECK_FALSE(COMBAT1::Combat_Ship_Participates_In_Pass(owner.Combat(), 3, false));

    DOCTEST_REQUIRE(COMBAT1::Select_Next_Strict_Ship(owner.Combat(), world,
                        COMBAT_SHIP_ACTION_NONE) == 0);
    DOCTEST_REQUIRE(owner.Combat().cur_ship == 1);
    DOCTEST_REQUIRE(COMBAT1::Select_Next_Strict_Ship(owner.Combat(), world,
                        COMBAT_SHIP_ACTION_DONE) == 0);
    DOCTEST_CHECK(owner.Combat().cur_ship == 2);

    owner.Combat().combat_data[3].stasis_source_idx = COMBAT_SHIP_NONE;
    DOCTEST_REQUIRE(COMBAT1::Select_Next_Strict_Ship(owner.Combat(), world,
                        COMBAT_SHIP_ACTION_DONE) == 0);
    DOCTEST_CHECK(owner.Combat().cur_ship == 3);
}

DOCTEST_TEST_CASE_FIXTURE(s_sequence_fixture, "turn-order stasis retention follows initiative and Time Warp gates") {
    owner.Combat().combat_data[3].stasis_source_idx = 1;

    struct s_case {
        uint16_t initiative;
        bool time_warp_only;
        bool time_warp_special;
        bool expected;
    };
    const s_case cases[] = {
        {0, false, false, false},
        {1, false, false, true},
        {1, true, false, false},
        {1, true, true, true},
    };

    for (const s_case& test_case : cases) {
        MOX::combat_init = test_case.initiative;
        owner.Combat().cur_ship = 3;
        if (test_case.time_warp_special) {
            struct_::Set_Bit_Field(owner.Combat().combat_data[3].special_device_flags, SPECIAL_TIME_WARP_FACILITATOR);
        }
        DOCTEST_CHECK(COMBAT1::Combat_Ship_Participates_In_Turn_Order(owner.Combat(),
                          3, test_case.time_warp_only) == test_case.expected);
    }
}

DOCTEST_TEST_CASE_FIXTURE(s_sequence_fixture, "strict owner-change advance preserves a capture-restored slot") {
    DOCTEST_REQUIRE(COMBAT1::Select_Next_Strict_Ship(owner.Combat(), world,
                        COMBAT_SHIP_ACTION_NONE) == 0);
    DOCTEST_REQUIRE(owner.Combat().cur_ship == 1);

    owner.Combat().ship_turn_order[MOX::cur_ptr] = -1;
    COMBAT1::Restore_Captured_Ship_To_Turn_Order(
        owner.Combat().ship_turn_order, MAX_COMBAT_SHIPS, owner.Combat().cur_ship);
    owner.Combat().combat_data[owner.Combat().cur_ship].owner = game::owner_slot{1};

    DOCTEST_REQUIRE(COMBAT1::Select_Next_Strict_Ship(owner.Combat(), world,
                        COMBAT_SHIP_ACTION_NONE) == 0);
    DOCTEST_CHECK(owner.Combat().cur_ship == 1);
    DOCTEST_CHECK(owner.Combat().ship_turn_order[MOX::cur_ptr] == 1);
}

DOCTEST_TEST_CASE("tactical combat turn limit uses the configured maximum") {
    auto combat_storage = Make_Test_Combat();
    auto& combat = *combat_storage;
    game::s_game_state world;
    memset(combat_data, 0, sizeof(combat_data));
    combat.combat_total_ship_count = 3;
    combat.attacking_faction = game::owner_slot{0};
    combat.combat_data[0].unit_status = 5;
    combat.combat_data[1].owner = game::owner_slot{0};
    combat.combat_data[1].unit_status = 0;
    combat.combat_data[1].is_captured = 0;
    combat.combat_data[2].owner = game::owner_slot{1};
    combat.combat_data[2].unit_status = 0;
    combat.combat_data[2].is_captured = 0;
    planet_defenses = 0;

    COMBAT1::max_combat_turns = 5;
    combat.combat_turn = 5;
    DOCTEST_CHECK(COMBAT1::Check_For_Winner(combat, world) == 0);
    combat.combat_turn = 6;
    DOCTEST_CHECK(COMBAT1::Check_For_Winner(combat, world) == -1);
    COMBAT1::max_combat_turns = 50;
}

DOCTEST_TEST_CASE_FIXTURE(s_sequence_fixture, "strict combat wait cost saturates at remaining movement") {
    COMBAT1::wait_movement_cost = UINT16_MAX;
    owner.Combat().combat_data[1].movement_left = 3;

    DOCTEST_REQUIRE(COMBAT1::Select_Next_Strict_Ship(owner.Combat(), world, COMBAT_SHIP_ACTION_NONE) == 0);
    DOCTEST_REQUIRE(owner.Combat().cur_ship == 1);
    DOCTEST_CHECK(COMBAT1::Select_Next_Strict_Ship(owner.Combat(), world, COMBAT_SHIP_ACTION_WAIT) == 0);
    DOCTEST_CHECK((owner.Combat().combat_data[1].movement_left == 0));
}

DOCTEST_TEST_CASE_FIXTURE(s_sequence_fixture, "strict combat wait charges each ship only once") {
    COMBAT1::wait_movement_cost = 4;

    DOCTEST_REQUIRE(COMBAT1::Select_Next_Strict_Ship(owner.Combat(), world, COMBAT_SHIP_ACTION_NONE) == 0);
    DOCTEST_REQUIRE(COMBAT1::Select_Next_Strict_Ship(owner.Combat(), world, COMBAT_SHIP_ACTION_WAIT) == 0);
    DOCTEST_CHECK((owner.Combat().combat_data[1].movement_left == 6));
    DOCTEST_REQUIRE(COMBAT1::Select_Next_Strict_Ship(owner.Combat(), world, COMBAT_SHIP_ACTION_WAIT) == 0);
    DOCTEST_REQUIRE(COMBAT1::Select_Next_Strict_Ship(owner.Combat(), world, COMBAT_SHIP_ACTION_WAIT) == 0);
    DOCTEST_REQUIRE(owner.Combat().cur_ship == 3);
    DOCTEST_CHECK(COMBAT1::Select_Next_Strict_Ship(owner.Combat(), world, COMBAT_SHIP_ACTION_WAIT) == 0);
    DOCTEST_CHECK((owner.Combat().combat_data[3].movement_left == 6));
}

DOCTEST_TEST_CASE_FIXTURE(s_sequence_fixture, "strict automatic wait cost is deferred until the wait stage") {
    COMBAT1::wait_movement_cost = 4;
    world.players[owner.Combat().combat_data[1].owner.code].objectives =
        PLAYER_OBJECTIVE_MILITARIST;

    DOCTEST_REQUIRE(COMBAT1::Select_Next_Strict_Ship(owner.Combat(), world, COMBAT_SHIP_ACTION_NONE) == 0);
    DOCTEST_REQUIRE(owner.Combat().cur_ship == 1);
    DOCTEST_REQUIRE(COMBAT1::Select_Next_Strict_Ship(owner.Combat(), world, COMBAT_SHIP_ACTION_AUTOMATIC) == 0);
    DOCTEST_CHECK((owner.Combat().combat_data[1].movement_left == 10));
    DOCTEST_REQUIRE(COMBAT1::Select_Next_Strict_Ship(owner.Combat(), world, COMBAT_SHIP_ACTION_DONE) == 0);
    DOCTEST_REQUIRE(COMBAT1::Select_Next_Strict_Ship(owner.Combat(), world, COMBAT_SHIP_ACTION_DONE) == 0);
    DOCTEST_CHECK((owner.Combat().combat_data[1].movement_left == 6));
}

DOCTEST_TEST_CASE_FIXTURE(s_sequence_fixture, "strict sequencing includes ships restored during the wait stage") {
    owner.Combat().ship_turn_order[2] = -10;
    COMBAT1::Reset_Strict_Combat_Sequence(owner.Combat());

    DOCTEST_REQUIRE(COMBAT1::Select_Next_Strict_Ship(owner.Combat(), world, COMBAT_SHIP_ACTION_NONE) == 0);
    DOCTEST_REQUIRE(COMBAT1::Select_Next_Strict_Ship(owner.Combat(), world, COMBAT_SHIP_ACTION_WAIT) == 0);
    DOCTEST_REQUIRE(COMBAT1::Select_Next_Strict_Ship(owner.Combat(), world, COMBAT_SHIP_ACTION_WAIT) == 0);
    DOCTEST_REQUIRE(owner.Combat().cur_ship == 2);

    COMBAT1::Restore_Captured_Ship_To_Turn_Order(
        owner.Combat().ship_turn_order, MAX_COMBAT_SHIPS, 3);
    DOCTEST_CHECK(COMBAT1::Select_Next_Strict_Ship(owner.Combat(), world, COMBAT_SHIP_ACTION_DONE) == 0);
    DOCTEST_CHECK(owner.Combat().cur_ship == 3);
}

DOCTEST_TEST_CASE_FIXTURE(s_sequence_fixture, "classic selection skips retreating and already-done ships") {
    TEST_STRICT_COMBAT_SEQUENCE::Set_Classic_(owner.Combat());
    owner.Combat().combat_data[1].is_retreating = 1;
    CMBTFIR2::Set_Combat_Ship_Done(owner.Combat(), 2);

    DOCTEST_CHECK(COMBAT1::Select_Next_Classic_Ship(owner.Combat(), world, COMBAT_SHIP_ACTION_NONE) == 0);
    DOCTEST_CHECK(owner.Combat().cur_ship == 3);
}

DOCTEST_TEST_CASE_FIXTURE(s_sequence_fixture, "strict combat sequencing skips side-ended ships") {
    owner.Combat().side_end_of_turn[0] = 1;

    DOCTEST_CHECK(COMBAT1::Select_Next_Strict_Ship(owner.Combat(), world, COMBAT_SHIP_ACTION_NONE) == 0);
    DOCTEST_CHECK(owner.Combat().cur_ship == 2);
    DOCTEST_CHECK(CMBTFIR2::Combat_Ship_Done(owner.Combat(), 1) == 1);
    DOCTEST_CHECK(CMBTFIR2::Combat_Ship_Done(owner.Combat(), 3) == 1);
}

DOCTEST_TEST_CASE_FIXTURE(s_sequence_fixture, "strict side wait moves every remaining friendly ship to the wait stage") {
    COMBAT1::wait_movement_cost = 4;

    DOCTEST_REQUIRE(COMBAT1::Select_Next_Strict_Ship(owner.Combat(), world, COMBAT_SHIP_ACTION_NONE) == 0);
    DOCTEST_REQUIRE(owner.Combat().cur_ship == 1);
    DOCTEST_REQUIRE(COMBAT1::Select_Next_Strict_Ship(owner.Combat(), world,
                        COMBAT_SHIP_ACTION_SIDE_WAIT) == 0);
    DOCTEST_CHECK(owner.Combat().cur_ship == 2);
    DOCTEST_CHECK((owner.Combat().combat_data[1].movement_left == 6));
    DOCTEST_CHECK((owner.Combat().combat_data[3].movement_left == 6));
}

DOCTEST_TEST_CASE_FIXTURE(s_sequence_fixture, "strict side wait records stasis ships before functional selection") {
    COMBAT1::wait_movement_cost = 4;
    owner.Combat().combat_data[3].stasis_source_idx = 1;

    DOCTEST_REQUIRE(COMBAT1::Select_Next_Strict_Ship(owner.Combat(), world,
                        COMBAT_SHIP_ACTION_NONE) == 0);
    DOCTEST_REQUIRE(owner.Combat().cur_ship == 1);
    DOCTEST_REQUIRE(COMBAT1::Select_Next_Strict_Ship(owner.Combat(), world,
                        COMBAT_SHIP_ACTION_SIDE_WAIT) == 0);
    DOCTEST_CHECK(owner.Combat().cur_ship == 2);
    DOCTEST_CHECK((owner.Combat().combat_data[3].movement_left == 6));
    DOCTEST_CHECK(owner.Combat().ship_turn_order[2] == -1);

    owner.Combat().combat_data[3].stasis_source_idx = COMBAT_SHIP_NONE;
    DOCTEST_REQUIRE(COMBAT1::Select_Next_Strict_Ship(owner.Combat(), world,
                        COMBAT_SHIP_ACTION_DONE) == 0);
    DOCTEST_CHECK(owner.Combat().cur_ship == 3);
    DOCTEST_CHECK((owner.Combat().combat_data[3].movement_left == 6));
    DOCTEST_CHECK_FALSE(COMBAT1::Combat_Side_Wait_Is_Available(owner.Combat()));
}

DOCTEST_TEST_CASE_FIXTURE(s_sequence_fixture, "strict side-waited stasis ships remain in the wait stage") {
    COMBAT1::wait_movement_cost = 4;
    owner.Combat().combat_data[3].stasis_source_idx = 1;

    DOCTEST_REQUIRE(COMBAT1::Select_Next_Strict_Ship(owner.Combat(), world,
                        COMBAT_SHIP_ACTION_NONE) == 0);
    DOCTEST_REQUIRE(COMBAT1::Select_Next_Strict_Ship(owner.Combat(), world,
                        COMBAT_SHIP_ACTION_SIDE_WAIT) == 0);
    DOCTEST_REQUIRE(COMBAT1::Select_Next_Strict_Ship(owner.Combat(), world,
                        COMBAT_SHIP_ACTION_DONE) == 0);
    DOCTEST_REQUIRE(owner.Combat().cur_ship == 1);

    owner.Combat().combat_data[3].stasis_source_idx = COMBAT_SHIP_NONE;
    DOCTEST_REQUIRE(COMBAT1::Select_Next_Strict_Ship(owner.Combat(), world,
                        COMBAT_SHIP_ACTION_DONE) == 0);
    DOCTEST_CHECK(owner.Combat().cur_ship == 3);
    DOCTEST_CHECK((owner.Combat().combat_data[3].movement_left == 6));
}

DOCTEST_TEST_CASE_FIXTURE(s_sequence_fixture, "strict side wait in the wait stage is a safe no-op") {
    COMBAT1::wait_movement_cost = 4;

    DOCTEST_REQUIRE(COMBAT1::Select_Next_Strict_Ship(owner.Combat(), world, COMBAT_SHIP_ACTION_NONE) == 0);
    DOCTEST_REQUIRE(COMBAT1::Select_Next_Strict_Ship(owner.Combat(), world, COMBAT_SHIP_ACTION_WAIT) == 0);
    DOCTEST_REQUIRE(COMBAT1::Select_Next_Strict_Ship(owner.Combat(), world, COMBAT_SHIP_ACTION_WAIT) == 0);
    DOCTEST_REQUIRE(COMBAT1::Select_Next_Strict_Ship(owner.Combat(), world, COMBAT_SHIP_ACTION_WAIT) == 0);
    DOCTEST_REQUIRE(owner.Combat().cur_ship == 3);
    const int16_t movement = owner.Combat().combat_data[3].movement_left;
    const int16_t pointer = MOX::cur_ptr;

    DOCTEST_CHECK(COMBAT1::Select_Next_Strict_Ship(owner.Combat(), world,
                      COMBAT_SHIP_ACTION_SIDE_WAIT) == 0);
    DOCTEST_CHECK(owner.Combat().cur_ship == 3);
    DOCTEST_CHECK(MOX::cur_ptr == pointer);
    DOCTEST_CHECK((owner.Combat().combat_data[3].movement_left == movement));
}

DOCTEST_TEST_CASE_FIXTURE(s_sequence_fixture, "strict exhaustion clears cursors and writes the queue sentinel") {

    DOCTEST_REQUIRE(COMBAT1::Select_Next_Strict_Ship(owner.Combat(), world, COMBAT_SHIP_ACTION_NONE) == 0);
    DOCTEST_REQUIRE(COMBAT1::Select_Next_Strict_Ship(owner.Combat(), world, COMBAT_SHIP_ACTION_DONE) == 0);
    DOCTEST_REQUIRE(COMBAT1::Select_Next_Strict_Ship(owner.Combat(), world, COMBAT_SHIP_ACTION_DONE) == 0);
    DOCTEST_REQUIRE(COMBAT1::Select_Next_Strict_Ship(owner.Combat(), world, COMBAT_SHIP_ACTION_DONE) == 1);
    DOCTEST_CHECK(owner.Combat().cur_ship == -1);
    DOCTEST_CHECK(MOX::cur_ptr == -1);
    DOCTEST_CHECK(owner.Combat().ship_turn_order[0] == -10);
}

DOCTEST_TEST_CASE_FIXTURE(s_sequence_fixture, "classic side wait yields to the opponent and dual waits resume attacker") {
    COMBAT1::ship_initiative = 1;
    COMBAT1::Reset_Combat_Side_Waits(owner.Combat());

    DOCTEST_REQUIRE(COMBAT1::Select_Next_Classic_Ship(owner.Combat(), world,
                        COMBAT_SHIP_ACTION_NONE) == 0);
    DOCTEST_REQUIRE(owner.Combat().cur_ship == 1);
    DOCTEST_REQUIRE(COMBAT1::Select_Next_Classic_Ship(owner.Combat(), world,
                        COMBAT_SHIP_ACTION_SIDE_WAIT) == 0);
    DOCTEST_CHECK(owner.Combat().cur_ship == 2);
    DOCTEST_REQUIRE(COMBAT1::Select_Next_Classic_Ship(owner.Combat(), world,
                        COMBAT_SHIP_ACTION_SIDE_WAIT) == 0);
    DOCTEST_CHECK(owner.Combat().combat_data[owner.Combat().cur_ship].owner.code ==
        owner.Combat().attacking_faction.code);
}

DOCTEST_TEST_CASE_FIXTURE(s_sequence_fixture, "classic initial selection starts at the first eligible ship") {
    TEST_STRICT_COMBAT_SEQUENCE::Set_Classic_(owner.Combat());

    DOCTEST_CHECK(COMBAT1::Select_Next_Classic_Ship(owner.Combat(), world, COMBAT_SHIP_ACTION_NONE) == 0);
    DOCTEST_CHECK(MOX::cur_ptr == 0);
    DOCTEST_CHECK(owner.Combat().cur_ship == 1);
}

DOCTEST_TEST_CASE_FIXTURE(s_sequence_fixture, "classic done visits each queue entry once and terminates") {
    TEST_STRICT_COMBAT_SEQUENCE::Set_Classic_(owner.Combat());

    DOCTEST_REQUIRE(COMBAT1::Select_Next_Classic_Ship(owner.Combat(), world, COMBAT_SHIP_ACTION_NONE) == 0);
    DOCTEST_CHECK(owner.Combat().cur_ship == 1);
    DOCTEST_REQUIRE(COMBAT1::Select_Next_Classic_Ship(owner.Combat(), world, COMBAT_SHIP_ACTION_DONE) == 0);
    DOCTEST_CHECK(owner.Combat().cur_ship == 2);
    DOCTEST_REQUIRE(COMBAT1::Select_Next_Classic_Ship(owner.Combat(), world, COMBAT_SHIP_ACTION_DONE) == 0);
    DOCTEST_CHECK(owner.Combat().cur_ship == 3);
    DOCTEST_CHECK(COMBAT1::Select_Next_Classic_Ship(owner.Combat(), world, COMBAT_SHIP_ACTION_DONE) == 1);
    DOCTEST_CHECK(owner.Combat().ship_turn_order[0] == -1);
    DOCTEST_CHECK(owner.Combat().ship_turn_order[1] == -1);
    DOCTEST_CHECK(owner.Combat().ship_turn_order[2] == -1);
    DOCTEST_CHECK(owner.Combat().cur_ship == -1);
    DOCTEST_CHECK(MOX::cur_ptr == -1);
}

DOCTEST_TEST_CASE_FIXTURE(s_sequence_fixture, "classic wait advances without consuming the current queue slot") {
    TEST_STRICT_COMBAT_SEQUENCE::Set_Classic_(owner.Combat());

    DOCTEST_REQUIRE(COMBAT1::Select_Next_Classic_Ship(owner.Combat(), world, COMBAT_SHIP_ACTION_NONE) == 0);
    DOCTEST_REQUIRE(owner.Combat().cur_ship == 1);
    DOCTEST_REQUIRE(COMBAT1::Select_Next_Classic_Ship(owner.Combat(), world, COMBAT_SHIP_ACTION_WAIT) == 0);
    DOCTEST_CHECK(owner.Combat().cur_ship == 2);
    DOCTEST_CHECK(owner.Combat().ship_turn_order[0] == 1);
    DOCTEST_REQUIRE(COMBAT1::Select_Next_Classic_Ship(owner.Combat(), world, COMBAT_SHIP_ACTION_DONE) == 0);
    DOCTEST_CHECK(owner.Combat().cur_ship == 3);
    DOCTEST_REQUIRE(COMBAT1::Select_Next_Classic_Ship(owner.Combat(), world, COMBAT_SHIP_ACTION_DONE) == 0);
    DOCTEST_CHECK(owner.Combat().cur_ship == 1);
}

DOCTEST_TEST_CASE_FIXTURE(s_sequence_fixture, "classic automatic advances once after caller consumes the ship") {
    TEST_STRICT_COMBAT_SEQUENCE::Set_Classic_(owner.Combat());
    MOX::cur_ptr = 0;
    owner.Combat().cur_ship = 1;
    owner.Combat().ship_turn_order[0] = -1;

    DOCTEST_REQUIRE(COMBAT1::Select_Next_Classic_Ship(owner.Combat(), world,
                        COMBAT_SHIP_ACTION_AUTOMATIC) == 0);
    DOCTEST_CHECK(MOX::cur_ptr == 1);
    DOCTEST_CHECK(owner.Combat().cur_ship == 2);
}

DOCTEST_TEST_CASE_FIXTURE(s_sequence_fixture, "classic selection skips invalid and side-ended queue entries") {
    TEST_STRICT_COMBAT_SEQUENCE::Set_Classic_(owner.Combat());
    owner.Combat().combat_data[1].is_captured = 1;
    owner.Combat().side_end_of_turn[1] = 1;

    DOCTEST_CHECK(COMBAT1::Select_Next_Classic_Ship(owner.Combat(), world, COMBAT_SHIP_ACTION_NONE) == 0);
    DOCTEST_CHECK(owner.Combat().cur_ship == 3);
}

DOCTEST_TEST_CASE_FIXTURE(s_sequence_fixture, "classic selection skips an undefended planet") {
    TEST_STRICT_COMBAT_SEQUENCE::Set_Classic_(owner.Combat());
    owner.Combat().combat_data[0].unit_status = 0;
    owner.Combat().combat_data[0].owner = game::owner_slot{1};
    owner.Combat().ship_turn_order[0] = 0;
    owner.Combat().ship_turn_order[1] = 1;
    owner.Combat().ship_turn_order[2] = 2;
    owner.Combat().ship_turn_order[3] = 3;
    owner.Combat().ship_turn_order[4] = -10;
    planet_defenses = 0;

    DOCTEST_CHECK(COMBAT1::Select_Next_Classic_Ship(owner.Combat(), world, COMBAT_SHIP_ACTION_NONE) == 0);
    DOCTEST_CHECK(owner.Combat().cur_ship == 1);
}

DOCTEST_TEST_CASE_FIXTURE(s_sequence_fixture, "classic side wait is ignored when the opponent is absent") {
    TEST_STRICT_COMBAT_SEQUENCE::Set_Classic_(owner.Combat());
    owner.Combat().ship_turn_order[1] = -1;

    DOCTEST_REQUIRE(COMBAT1::Select_Next_Classic_Ship(owner.Combat(), world, COMBAT_SHIP_ACTION_NONE) == 0);
    DOCTEST_REQUIRE(owner.Combat().cur_ship == 1);
    DOCTEST_CHECK(COMBAT1::Select_Next_Classic_Ship(owner.Combat(), world,
                      COMBAT_SHIP_ACTION_SIDE_WAIT) == 0);
    DOCTEST_CHECK(owner.Combat().cur_ship == 1);
}

DOCTEST_TEST_CASE_FIXTURE(s_sequence_fixture, "classic side wait resets between tactical turns") {
    TEST_STRICT_COMBAT_SEQUENCE::Set_Classic_(owner.Combat());

    DOCTEST_REQUIRE(COMBAT1::Select_Next_Classic_Ship(owner.Combat(), world, COMBAT_SHIP_ACTION_NONE) == 0);
    DOCTEST_REQUIRE(COMBAT1::Select_Next_Classic_Ship(owner.Combat(), world,
                        COMBAT_SHIP_ACTION_SIDE_WAIT) == 0);
    DOCTEST_REQUIRE(owner.Combat().cur_ship == 2);
    COMBAT1::Reset_Combat_Side_Waits(owner.Combat());
    MOX::cur_ptr = -1;
    owner.Combat().cur_ship = -1;
    DOCTEST_CHECK(COMBAT1::Select_Next_Classic_Ship(owner.Combat(), world, COMBAT_SHIP_ACTION_NONE) == 0);
    DOCTEST_CHECK(owner.Combat().cur_ship == 1);
}

DOCTEST_TEST_CASE_FIXTURE(s_sequence_fixture, "side wait has no effect when initiative is disabled") {
    COMBAT1::ship_initiative = 0;
    MOX::combat_init = 0;
    MOX::cur_ptr = 1;
    owner.Combat().cur_ship = 2;

    DOCTEST_CHECK(COMBAT1::Select_Next_Classic_Ship(owner.Combat(), world,
                      COMBAT_SHIP_ACTION_SIDE_WAIT) == 0);
    DOCTEST_CHECK(MOX::cur_ptr == 1);
    DOCTEST_CHECK(owner.Combat().cur_ship == 2);
}

DOCTEST_TEST_CASE("side wait uses the 1.50 tactical message value") {
    DOCTEST_CHECK(TACTICAL_NET_MSG_SIDE_WAIT == 10017);
    DOCTEST_CHECK(COMBAT_SHIP_ACTION_SIDE_WAIT != COMBAT_SHIP_ACTION_WAIT);
}

DOCTEST_TEST_CASE_FIXTURE(s_sequence_fixture, "combat side wait field is local and consumes only its field id") {
    next_hotkey_field = 77;
    last_hotkey.clear();
    owner.Combat().cur_ship = 1;

    DOCTEST_CHECK(COMBAT1::Combat_Side_Wait_Is_Available(owner.Combat()));
    DOCTEST_CHECK(COMBAT1::Add_Combat_Side_Wait_Field(owner.Combat()) == 77);
    DOCTEST_CHECK(last_hotkey == "h");

    int16_t ordinary_input = 76;
    DOCTEST_CHECK_FALSE(COMBAT1::Consume_Combat_Side_Wait_Input(&ordinary_input));
    DOCTEST_CHECK(ordinary_input == 76);
    int16_t side_wait_input = 77;
    DOCTEST_CHECK(COMBAT1::Consume_Combat_Side_Wait_Input(&side_wait_input));
    DOCTEST_CHECK(side_wait_input == 0);

    owner.Combat().cur_ship = 2;
    DOCTEST_CHECK_FALSE(COMBAT1::Combat_Side_Wait_Is_Available(owner.Combat()));
    DOCTEST_CHECK(COMBAT1::Add_Combat_Side_Wait_Field(owner.Combat()) == -100);
}

DOCTEST_TEST_CASE_FIXTURE(s_sequence_fixture, "combat side wait field is absent when initiative is disabled") {
    MOX::combat_init = 0;
    owner.Combat().cur_ship = 1;

    DOCTEST_CHECK_FALSE(COMBAT1::Combat_Side_Wait_Is_Available(owner.Combat()));
    DOCTEST_CHECK(COMBAT1::Add_Combat_Side_Wait_Field(owner.Combat()) == -100);
    DOCTEST_CHECK(COMBAT1::Select_After_Combat_Side_Wait(owner.Combat(), world) == 0);
    DOCTEST_CHECK(owner.Combat().cur_ship == 1);
}

DOCTEST_TEST_CASE_FIXTURE(s_sequence_fixture, "combat side wait field is absent during the strict wait stage") {
    DOCTEST_REQUIRE(COMBAT1::Select_Next_Strict_Ship(owner.Combat(), world, COMBAT_SHIP_ACTION_NONE) == 0);
    DOCTEST_REQUIRE(COMBAT1::Select_Next_Strict_Ship(owner.Combat(), world, COMBAT_SHIP_ACTION_WAIT) == 0);
    DOCTEST_REQUIRE(COMBAT1::Select_Next_Strict_Ship(owner.Combat(), world, COMBAT_SHIP_ACTION_WAIT) == 0);
    DOCTEST_REQUIRE(COMBAT1::Select_Next_Strict_Ship(owner.Combat(), world, COMBAT_SHIP_ACTION_WAIT) == 0);

    DOCTEST_CHECK_FALSE(COMBAT1::Combat_Side_Wait_Is_Available(owner.Combat()));
    DOCTEST_CHECK(COMBAT1::Add_Combat_Side_Wait_Field(owner.Combat()) == -100);
}

DOCTEST_TEST_CASE("combat side wait message has value 10017 and zero arguments") {
    game::s_game owner;
    Bind_Combat_Buffers(owner.Combat());
    TEST_STRICT_COMBAT_SEQUENCE::Reset_(owner.Combat(), owner.world);
    sent_message_count = 0;
    memset(&sent_tactical_message, 0xff, sizeof(sent_tactical_message));
    MOX::cur_combat_x = 12;
    MOX::cur_combat_y = 34;
    owner.world.players[1].network_player_id = 9;
    owner.world.random_seed = 0x12345678;

    DOCTEST_CHECK(COMBAT1::Send_Combat_Side_Wait_Message(owner, game::id_player{1}) == 1);
    DOCTEST_CHECK(sent_message_count == 1);
    DOCTEST_CHECK(sent_net_id == 9);
    DOCTEST_CHECK(sent_packet_type == TACTICAL_NET_PACKET_ACTION);
    DOCTEST_CHECK(sent_tactical_message.viewport_x == 12);
    DOCTEST_CHECK(sent_tactical_message.viewport_y == 34);
    DOCTEST_CHECK(sent_tactical_message.random_seed == 0x12345678);
    DOCTEST_CHECK(sent_tactical_message.message_code == TACTICAL_NET_MSG_SIDE_WAIT);
    DOCTEST_CHECK(sent_tactical_message.arg1 == 0);
    DOCTEST_CHECK(sent_tactical_message.arg2 == 0);
    DOCTEST_CHECK(sent_tactical_message.arg3 == 0);
}

DOCTEST_TEST_CASE_FIXTURE(s_sequence_fixture, "strict initiative comparator uses complete attack values and stable ties") {
    owner.Combat().combat_data[1].tac_val_attack = 19;
    owner.Combat().combat_data[2].tac_val_attack = 11;
    owner.Combat().combat_data[3].tac_val_attack = 10;
    owner.Combat().combat_data[1].current_speed = 0;
    owner.Combat().combat_data[2].current_speed = 0;
    owner.Combat().combat_data[3].current_speed = 0;

    int16_t first = 1;
    int16_t second = 2;
    int16_t third = 3;
    DOCTEST_CHECK(COMBAT1::Compare_Combat_Ships(world, owner.Combat(), first, second) < 0);
    DOCTEST_CHECK(COMBAT1::Compare_Combat_Ships(world, owner.Combat(), second, third) < 0);
    DOCTEST_CHECK(COMBAT1::Compare_Combat_Ships(world, owner.Combat(), first, third) < 0);

    owner.Combat().combat_data[1].tac_val_attack = 10;
    owner.Combat().combat_data[2].tac_val_attack = 10;
    owner.Combat().combat_data[1].crew_quality = CREW_QUALITY_REGULAR;
    owner.Combat().combat_data[2].crew_quality = CREW_QUALITY_ELITE;
    DOCTEST_CHECK(COMBAT1::Compare_Combat_Ships(world, owner.Combat(), first, second) > 0);
}

DOCTEST_TEST_CASE_FIXTURE(s_sequence_fixture, "strict initiative compares Antaran owner 8 by crew quality") {
    COMBAT1::ship_initiative = 2;
    owner.Combat().combat_data[1].owner = game::owner_slot{NONPLAYER_SHIP_TYPE_ANTARAN};
    owner.Combat().combat_data[1].tac_val_attack = 10;
    owner.Combat().combat_data[1].crew_quality = CREW_QUALITY_REGULAR;
    owner.Combat().combat_data[2].owner = game::owner_slot{0};
    owner.Combat().combat_data[2].tac_val_attack = 10;
    owner.Combat().combat_data[2].crew_quality = CREW_QUALITY_ELITE;
    owner.Combat().combat_data[3].unit_status = 5;

    DOCTEST_REQUIRE(COMBAT1::Select_Next_Strict_Ship(owner.Combat(), world,
                        COMBAT_SHIP_ACTION_NONE) == 0);
    DOCTEST_CHECK(owner.Combat().cur_ship == 2);
}

DOCTEST_TEST_CASE_FIXTURE(s_sequence_fixture, "initiative follows ship key for experience and roster order for exact ties") {
    auto& state = world;
    const game::id_ship first_key{90001}, second_key{90000};
    ship_slots::Resize(state, 2);
    state.next_ship_id = 90002;
    test_ships::Rows(state).Replace_Row(0, s_ship_data{.crew_experience = 80, .id = first_key});
    test_ships::Rows(state).Replace_Row(1, s_ship_data{.crew_experience = 20, .id = second_key});
    owner.Combat().combat_data[1].ship_id = first_key;
    owner.Combat().combat_data[2].ship_id = second_key;
    owner.Combat().combat_data[2].tac_val_attack = owner.Combat().combat_data[1].tac_val_attack;
    int16_t first = 1, second = 2;

    test_ships::Rows(state).Swap_Rows(0, 1);
    DOCTEST_CHECK(COMBAT1::Compare_Combat_Ships(state, owner.Combat(), first, second) < 0);
    test_ships::Rows(state)[0].crew_experience = 80;
    DOCTEST_CHECK(COMBAT1::Compare_Combat_Ships(state, owner.Combat(), first, second) > 0);
}

DOCTEST_TEST_CASE("sphere safety scoring handles thousands of flyer groups") {
    auto combat_storage = Make_Test_Combat();
    auto& combat = *combat_storage;
    game::s_game_state world;
    memset(combat_data, 0, sizeof(combat_data));
    memset(missiles, 0, sizeof(missiles));
    combat.combat_total_ship_count = 1;
    combat.combat_data[0].owner = game::owner_slot{0};
    ship_center_offset_x = 0;
    ship_center_offset_y = 0;
    TECHDATA::weapons[WEAPON_INTERCEPTOR].type = WEAPON_TYPE_FIGHTER;
    for (int16_t i = 0; i < MAX_COMBAT_FLYERS_PER_SIDE; ++i) {
        combat.missile[i].type = WEAPON_INTERCEPTOR;
        combat.missile[i].quantity = 396;
        combat.missile[i].owner = game::owner_slot{0};
    }
    DOCTEST_CHECK_FALSE(CMBTAI::Safe_To_Fire_Sphere_Weapon(combat, world, 0));
    for (int16_t i = 0; i < MAX_COMBAT_FLYERS_PER_SIDE; ++i) {
        combat.missile[i].owner = game::owner_slot{1};
    }
    DOCTEST_CHECK(CMBTAI::Safe_To_Fire_Sphere_Weapon(combat, world, 0));
    memset(missiles, 0, sizeof(missiles));
}

DOCTEST_TEST_CASE("tactical special references work beyond the byte index domain") {
    auto combat_storage = Make_Test_Combat();
    auto& combat = *combat_storage;
    game::s_game_state world;
    TEST_TRACTOR_POWER::Reset_(combat);
    combat.combat_data[256] = combat.combat_data[0];
    combat.combat_data[255] = combat.combat_data[1];
    combat.combat_total_ship_count = 257;
    combat.combat_data[1].special_cooldown = COMBAT_SHIP_NONE;
    combat.combat_data[255].special_cooldown = 256;
    DOCTEST_CHECK(COMBAT1::Calc_Current_Speed(world, combat, 256) == 0);
    combat.combat_data[255].special_cooldown = COMBAT_SHIP_NONE;
    DOCTEST_CHECK(COMBAT1::Calc_Current_Speed(world, combat, 256) == 10);
    combat.combat_data[256].stasis_source_idx = 255;
    DOCTEST_CHECK(CMBTMOV1::Ship_Is_In_Stasis(combat, 256) == 1);
    DOCTEST_CHECK(COMBAT1::Get_Number_Of_Ships_In_Stasis(combat, 255) == 1);
    combat.combat_data[256].stasis_source_idx = COMBAT_SHIP_NONE;
    DOCTEST_CHECK(CMBTMOV1::Ship_Is_In_Stasis(combat, 256) == 0);
    combat.combat_data[256].black_hole_source_idx = 255;
    DOCTEST_CHECK(CMBTMOV1::Ship_In_Black_Hole(combat, 256));
    combat.combat_data[256].black_hole_source_idx = COMBAT_SHIP_NONE;
    DOCTEST_CHECK_FALSE(CMBTMOV1::Ship_In_Black_Hole(combat, 256));
}

DOCTEST_TEST_CASE("a ship marked with a drive it has no hits for has no speed, without dividing by zero") {
    auto combat_storage = Make_Test_Combat();
    auto& combat = *combat_storage;
    game::s_game_state world;
    TEST_TRACTOR_POWER::Reset_(combat);
    combat.combat_total_ship_count = 1;
    combat.combat_data[0].ship_id = game::NO_SHIP; // a battlestation
    combat.combat_data[0].ftl_type = 1;  // as SELF DESTRUCT marks it while it blows up
    combat.combat_data[0].drive_max_hits = 0;
    combat.combat_data[0].drive_current_hits = 0;
    combat.combat_data[0].owner = game::owner_slot{0};
    DOCTEST_CHECK(COMBAT1::Calc_Current_Speed(world, combat, 0) == 0);
    combat.combat_data[0].owner = game::owner_slot{12}; // the monsters' branch
    DOCTEST_CHECK(COMBAT1::Calc_Current_Speed(world, combat, 0) == 0);
    TEST_TRACTOR_POWER::Reset_(combat);
}

DOCTEST_TEST_CASE("large battlefield movement does not overflow or cap distance at 81") {
    auto combat_storage = Make_Test_Combat();
    auto& combat = *combat_storage;
    TEST_TRACTOR_POWER::Reset_(combat);
    combat.combat_grid_height = MAX_COMBAT_GRID_HEIGHT;
    combat.combat_data[0].x = 0;
    combat.combat_data[0].y = 0;
    const int16_t facing = CMBTMOV1::Get_Facing(0, 0, 80, 339);
    combat.combat_data[0].facing_dir = (int8_t)facing;
    DOCTEST_CHECK(CMBTMOV1::Move_Cost(combat, 0, 80, 339) == 349);
    memset(combat.combat_grid, -1, sizeof(combat.combat_grid));
    combat.combat_grid[80][339] = 2000;
    DOCTEST_CHECK(CMBTMOV1::Ship_In_Legal_Square(combat, 0, 1600, 6780, 1600, 6780) == 1);
    DOCTEST_CHECK(CMBTMOV1::Ship_In_Legal_Square(combat, 0, 1600, 6800, 1600, 6800) == 0);
    combat.combat_grid_height = ORIGINAL_COMBAT_GRID_HEIGHT;
}

DOCTEST_TEST_CASE("tractor speed uses the configured hull threshold") {
    auto combat_storage = Make_Test_Combat();
    auto& combat = *combat_storage;
    game::s_game_state world;
    TEST_TRACTOR_POWER::Reset_(combat);

    DOCTEST_CHECK(COMBAT1::Calc_Current_Speed(world, combat, 0) == 0);

    COMBAT1::tractors_to_stop[SHIP_SIZE_LARGE] = 4;
    DOCTEST_CHECK(COMBAT1::Calc_Current_Speed(world, combat, 0) == 3);
}

DOCTEST_TEST_CASE("tractor speed zero-extends native weapon counts") {
    auto combat_storage = Make_Test_Combat();
    auto& combat = *combat_storage;
    game::s_game_state world;
    TEST_TRACTOR_POWER::Reset_(combat);
    combat.combat_data[1].weapons[0].count = (int8_t)200;
    COMBAT1::tractors_to_stop[SHIP_SIZE_LARGE] = 255;

    DOCTEST_CHECK(COMBAT1::Calc_Current_Speed(world, combat, 0) == 3);
}

DOCTEST_TEST_CASE("large tractor aggregates remain positive") {
    auto combat_storage = Make_Test_Combat();
    auto& combat = *combat_storage;
    game::s_game_state world;
    TEST_TRACTOR_POWER::Reset_(combat);
    combat.combat_total_ship_count = 43;
    COMBAT1::tractors_to_stop[SHIP_SIZE_LARGE] = 255;
    for (int16_t ship_idx = 1; ship_idx < 43; ++ship_idx) {
        s_combat_data* tractor = &combat.combat_data[ship_idx];
        tractor->special_cooldown = 0;
        tractor->stasis_source_idx = COMBAT_SHIP_NONE;
        for (int weapon_idx = 0; weapon_idx < 8; ++weapon_idx) {
            tractor->weapons[weapon_idx].weapon_id = WEAPON_TRACTOR_BEAM;
            tractor->weapons[weapon_idx].count = 99;
        }
    }

    DOCTEST_CHECK(COMBAT1::Calc_Current_Speed(world, combat, 0) == 0);
}

DOCTEST_TEST_CASE("retreat validation preserves rotation-time capture state") {
    auto combat_storage = Make_Test_Combat();
    auto& combat = *combat_storage;
    game::s_game_state world;
    TEST_TRACTOR_POWER::Reset_(combat);
    COMBAT1::tractors_to_stop[SHIP_SIZE_LARGE] = 4;
    s_combat_data* ship = &combat.combat_data[0];
    ship->is_retreating = 1;

    DOCTEST_REQUIRE(COMBAT1::Validate_Retreating_Ship(combat, world, 0));

    ship->owner = game::owner_slot{1};
    ship->is_captured = 1;
    ship->is_retreating = 0;

    DOCTEST_CHECK_FALSE(COMBAT1::Validate_Retreating_Ship(combat, world, 0));
    DOCTEST_CHECK(ship->owner.code == 1);
    DOCTEST_CHECK(ship->is_captured == 1);
    DOCTEST_CHECK(ship->unit_status == 0);
    DOCTEST_CHECK(ship->is_retreating == 0);
}

DOCTEST_TEST_CASE("retreat validation rejects rotation-time immobilization") {
    auto combat_storage = Make_Test_Combat();
    auto& combat = *combat_storage;
    game::s_game_state world;
    TEST_TRACTOR_POWER::Reset_(combat);
    COMBAT1::tractors_to_stop[SHIP_SIZE_LARGE] = 4;
    s_combat_data* ship = &combat.combat_data[0];
    ship->is_retreating = 1;
    ship->movement_left = 3;

    DOCTEST_REQUIRE(COMBAT1::Validate_Retreating_Ship(combat, world, 0));

    ship->drive_current_hits = 0;

    DOCTEST_CHECK_FALSE(COMBAT1::Validate_Retreating_Ship(combat, world, 0));
    DOCTEST_CHECK(ship->unit_status == 0);
    DOCTEST_CHECK(ship->is_retreating == 0);
    DOCTEST_CHECK((ship->movement_left == 0));
}

DOCTEST_TEST_CASE("retreat validation rejects telepathic capture without a captured flag") {
    auto combat_storage = Make_Test_Combat();
    auto& combat = *combat_storage;
    game::s_game_state world;
    TEST_TRACTOR_POWER::Reset_(combat);
    COMBAT1::tractors_to_stop[SHIP_SIZE_LARGE] = 4;
    s_combat_data* ship = &combat.combat_data[0];
    ship->is_retreating = 1;

    DOCTEST_REQUIRE(COMBAT1::Validate_Retreating_Ship(combat, world, 0));

    ship->owner = game::owner_slot{1};
    ship->is_captured = 0;
    ship->is_retreating = 0;

    DOCTEST_CHECK_FALSE(COMBAT1::Validate_Retreating_Ship(combat, world, 0));
    DOCTEST_CHECK(ship->owner.code == 1);
    DOCTEST_CHECK(ship->is_captured == 0);
    DOCTEST_CHECK(ship->unit_status == 0);
    DOCTEST_CHECK(ship->is_retreating == 0);
}

DOCTEST_TEST_CASE("Trans-Dimensional combat speed uses the configured bonus") {
    auto combat_storage = Make_Test_Combat();
    auto& combat = *combat_storage;
    game::s_game_state world;
    TEST_TRACTOR_POWER::Reset_(combat);
    combat.combat_total_ship_count = 1;
    combat.combat_data[0].owner = game::owner_slot{0};
    world.players[0].traits[TRAIT_TRANS_DIMENSIONAL] = 1;
    COMBAT1::td_combat_speed_bonus = 7;

    DOCTEST_CHECK(COMBAT1::Calc_Current_Speed(world, combat, 0) == 17);

    COMBAT1::td_combat_speed_bonus = 4;
}

DOCTEST_TEST_CASE("real driveless ships retain Trans-Dimensional and tractor modifiers") {
    auto combat_storage = Make_Test_Combat();
    auto& combat = *combat_storage;
    game::s_game_state world;
    TEST_TRACTOR_POWER::Reset_(combat);
    s_combat_data* target = &combat.combat_data[0];
    target->ship_id = game::id_ship{static_cast<uint32_t>(0)};
    target->owner = game::owner_slot{0};
    target->ftl_type = DRIVE_NO_DRIVE;
    world.players[0].traits[TRAIT_TRANS_DIMENSIONAL] = 1;
    COMBAT1::td_combat_speed_bonus = 7;

    combat.combat_total_ship_count = 1;
    DOCTEST_CHECK(COMBAT1::Calc_Current_Speed(world, combat, 0) == 7);

    combat.combat_total_ship_count = 2;
    COMBAT1::tractors_to_stop[SHIP_SIZE_LARGE] = 4;
    DOCTEST_CHECK(COMBAT1::Calc_Current_Speed(world, combat, 0) == 2);

    target->ship_id = game::NO_SHIP;
    DOCTEST_CHECK(COMBAT1::Calc_Current_Speed(world, combat, 0) == 0);

    target->ship_id = game::id_ship{static_cast<uint32_t>(0)};
    target->black_hole_source_idx = 1;
    DOCTEST_CHECK(COMBAT1::Calc_Current_Speed(world, combat, 0) == 0);

    COMBAT1::td_combat_speed_bonus = 4;
}

DOCTEST_TEST_CASE("ship officers prevent automatic out-of-ammo retreat") {
    auto combat_storage = Make_Test_Combat();
    auto& combat = *combat_storage;
    memset(combat_data, 0, sizeof(combat_data));
    has_energy_absorber = false;
    has_damper_field = false;
    has_hard_shields = false;
    has_phase_shifter = false;
    has_sub_space_teleporter = false;

    combat.combat_data[0].officer_id = game::NO_LEADER;
    DOCTEST_CHECK(CMBTAI::Is_Ship_Out_Of_Ammo(combat, 0) == 1);

    combat.combat_data[0].officer_id = game::id_leader{0};
    DOCTEST_CHECK(CMBTAI::Is_Ship_Out_Of_Ammo(combat, 0) == 0);
}

DOCTEST_TEST_CASE("ship range exposes tactical squares without changing legacy range") {
    auto combat_storage = Make_Test_Combat();
    auto& combat = *combat_storage;
    game::s_game_state world;
    memset(combat_data, 0, sizeof(combat_data));
    combat.combat_data[0].x = 10;
    combat.combat_data[0].y = 10;
    combat.combat_data[1].x = 16;
    combat.combat_data[1].y = 10;

    DOCTEST_CHECK(CMBTAI::Range_To_Ship_Squares(world, combat, 0, 1) == 6);
    DOCTEST_CHECK(CMBTAI::Range_To_Ship(world, combat, 0, 1) == 2);
}

DOCTEST_TEST_CASE("ship to point range measures pixels before scaling") {
    auto combat_storage = Make_Test_Combat();
    auto& combat = *combat_storage;
    const game::s_game_state world;
    memset(combat_data, 0, sizeof(combat_data));
    ship_center_offset_x = 0;
    ship_center_offset_y = 0;

    DOCTEST_CHECK(CMBTAI::Range_To_XY(combat, world, 0, 2, 19) == 1);

    ship_center_offset_x = 20;
    DOCTEST_CHECK(CMBTAI::Range_To_XY(combat, world, 0, 20, 0) == 0);
    DOCTEST_CHECK(CMBTAI::Range_To_XY_From_Corner(combat, 0, 20, 0) == 1);

    ship_center_offset_x = 0;
}

DOCTEST_TEST_CASE("missile target selection excludes range thirty") {
    auto combat_storage = Make_Test_Combat();
    auto& combat = *combat_storage;
    game::s_game_state world;
    TEST_EXPECTED_DAMAGE::Reset_();
    target_is_legal = true;
    weapon_in_range = true;
    ship_center_offset_x = 0;
    ship_center_offset_y = 0;

    combat.combat_data[1].owner = game::owner_slot{1};
    s_combat_weapon_slot* slot = &combat.combat_data[1].weapons[0];
    slot->weapon_id = WEAPON_LASER_CANNON;
    slot->count = 1;
    slot->shots_left = 1;
    slot->ammo = -1;
    slot->active = 1;
    slot->arc = WEAPON_FIRING_ARC_ALL_SECTORS;
    TECHDATA::weapons[WEAPON_LASER_CANNON].type = WEAPON_TYPE_BEAM;
    TECHDATA::weapons[WEAPON_LASER_CANNON].min_damage = 10;
    TECHDATA::weapons[WEAPON_LASER_CANNON].max_damage = 10;

    s_missile* missile = &combat.missile[0];
    missile->type = WEAPON_NUCLEAR_MISSILE;
    missile->owner = game::owner_slot{0};
    missile->quantity = 1;
    missile->target_unit_idx = 1;
    missile->x = 1700;
    TECHDATA::weapons[WEAPON_NUCLEAR_MISSILE].type = WEAPON_TYPE_MISSILE;
    TECHDATA::weapons[WEAPON_NUCLEAR_MISSILE].max_damage = 2;
    MOX::ordnance_bonus[0] = 100;

    int32_t value = 0;
    DOCTEST_CHECK(CMBTAI::Get_Current_Missile_Target(combat, world, 1, &value) == 0);
    DOCTEST_CHECK(value > -5000);

    missile->x = 1760;
    DOCTEST_CHECK(CMBTAI::Get_Current_Missile_Target(combat, world, 1, &value) == -1);
    DOCTEST_CHECK(value == -20000);

    weapon_in_range = false;
}

DOCTEST_TEST_CASE("round teleporter excludes square corners") {
    auto combat_storage = Make_Test_Combat();
    auto& combat = *combat_storage;
    memset(combat_data, 0, sizeof(combat_data));
    combat.combat_data[0].x = 20;
    combat.combat_data[0].y = 20;
    CMBTMOV1::sub_space_teleporter_range = 20;

    CMBTMOV1::round_teleporter = 0;
    DOCTEST_CHECK(CMBTMOV1::Teleporter_Destination_In_Range(combat,
        0, 40 * 20, 40 * 20));

    CMBTMOV1::round_teleporter = 1;
    DOCTEST_CHECK_FALSE(CMBTMOV1::Teleporter_Destination_In_Range(combat,
        0, 40 * 20, 40 * 20));
    DOCTEST_CHECK(CMBTMOV1::Teleporter_Destination_In_Range(combat,
        0, 40 * 20, 20 * 20));
}

DOCTEST_TEST_CASE("Sub-Space Teleporter range is independent of ship speed") {
    auto combat_storage = Make_Test_Combat();
    auto& combat = *combat_storage;
    memset(combat_data, 0, sizeof(combat_data));
    for (int x = 0; x < combat.combat_grid_width; ++x) {
        for (int y = 0; y < combat.combat_grid_height; ++y) {
            combat.combat_grid[x][y] = -1;
        }
    }
    combat.combat_data[0].x = 40;
    combat.combat_data[0].y = 34;
    has_sub_space_teleporter = true;
    has_phase_shifter = false;
    sub_space_teleporter_enabled = true;
    teleporter_used = 0;
    CMBTMOV1::round_teleporter = 0;
    CMBTMOV1::sub_space_teleporter_range = 5;

    COMBAT1::Set_Legal_Moves(combat, 0, 30, 0);

    DOCTEST_CHECK(combat.combat_grid[45][34] == 2000);
    DOCTEST_CHECK(combat.combat_grid[46][34] == -1);

    has_sub_space_teleporter = false;
    has_phase_shifter = true;
    for (int x = 0; x < combat.combat_grid_width; ++x) {
        for (int y = 0; y < combat.combat_grid_height; ++y) {
            combat.combat_grid[x][y] = -1;
        }
    }

    COMBAT1::Set_Legal_Moves(combat, 0, 7, 0);

    DOCTEST_CHECK(combat.combat_grid[47][34] == 2000);
    DOCTEST_CHECK(combat.combat_grid[48][34] == -1);

    has_sub_space_teleporter = true;
    for (int x = 0; x < combat.combat_grid_width; ++x) {
        for (int y = 0; y < combat.combat_grid_height; ++y) {
            combat.combat_grid[x][y] = -1;
        }
    }

    COMBAT1::Set_Legal_Moves(combat, 0, 7, 0);

    DOCTEST_CHECK(combat.combat_grid[47][34] == 2000);
    DOCTEST_CHECK(combat.combat_grid[48][34] == -1);

    has_sub_space_teleporter = false;
    has_phase_shifter = false;
}

DOCTEST_TEST_CASE("destroyed cloak devices update combat cloak state") {
    int8_t cloak_state = 1;
    COMBAT1::Handle_Destroyed_Cloak(&cloak_state, 0, false, false, false);
    DOCTEST_CHECK(cloak_state == 2);

    cloak_state = 4;
    COMBAT1::Handle_Destroyed_Cloak(&cloak_state, 10, true, true, false);
    DOCTEST_CHECK(cloak_state == 1);

    cloak_state = 6;
    COMBAT1::Handle_Destroyed_Cloak(&cloak_state, 10, true, true, false);
    DOCTEST_CHECK(cloak_state == 2);

    cloak_state = 7;
    COMBAT1::Handle_Destroyed_Cloak(&cloak_state, 10, true, true, false);
    DOCTEST_CHECK(cloak_state == 3);

    cloak_state = 4;
    COMBAT1::Handle_Destroyed_Cloak(&cloak_state, 10, true, false, false);
    DOCTEST_CHECK(cloak_state == 6);
}

DOCTEST_TEST_CASE("combat damage storage uses the percentage of lost hit points") {
    DOCTEST_CHECK(COMBINIT::Damage_Percent_From_Hits(14, 10) == 28);
    DOCTEST_CHECK(COMBINIT::Damage_Percent_From_Hits(9, 6) == 33);
    DOCTEST_CHECK(COMBINIT::Damage_Percent_From_Hits(20, 13) == 35);
    DOCTEST_CHECK(COMBINIT::Damage_Percent_From_Hits(0, 0) == 0);
}

DOCTEST_TEST_CASE("combat damage storage reconstructs surviving fighter units") {
    DOCTEST_CHECK(COMBINIT::Surviving_Weapon_Count_From_Hits(7, 3) == 3);
    DOCTEST_CHECK(COMBINIT::Surviving_Weapon_Count_From_Hits(6, 3) == 2);
    DOCTEST_CHECK(COMBINIT::Surviving_Weapon_Count_From_Hits(99, 1) == 99);
    DOCTEST_CHECK(COMBINIT::Surviving_Weapon_Count_From_Hits(128, 1) == 128);
    DOCTEST_CHECK(COMBINIT::Surviving_Weapon_Count_From_Hits(0, 3) == 0);
    DOCTEST_CHECK(COMBINIT::Surviving_Weapon_Count_From_Hits(7, 0) == 0);
}

DOCTEST_TEST_CASE("simulated rotation restores missile bearing") {
    game::s_game owner;
    Bind_Combat_Buffers(owner.Combat());
    TEST_MISSILE_BEARING::Reset_(owner.Combat());

    int16_t target_facing = 1;
    CMBTMOV1::Rotate_Ship_Until_Impact(owner, 0, &target_facing);

    DOCTEST_CHECK((owner.Combat().missile[0].x == 100));
    DOCTEST_CHECK((owner.Combat().missile[0].y == 50));
    DOCTEST_CHECK((owner.Combat().missile[0].travel_dist == 60));
    DOCTEST_CHECK(owner.Combat().missile[0].facing_dir == 3);
}

DOCTEST_TEST_CASE("missile threat uses the requested missile") {
    auto combat_storage = Make_Test_Combat();
    auto& combat = *combat_storage;
    game::s_game_state world;
    TEST_EXPECTED_DAMAGE::Reset_();
    MOX::ordnance_bonus[0] = 100;
    combat.combat_data[1].shield_current_hits = 1;
    TECHDATA::shields[0].shield_class = 10;
    TECHDATA::weapons[WEAPON_NUCLEAR_MISSILE].type = WEAPON_TYPE_MISSILE;
    TECHDATA::weapons[WEAPON_NUCLEAR_MISSILE].max_damage = 5;
    TECHDATA::weapons[WEAPON_MERCULITE_MISSILE].type = WEAPON_TYPE_MISSILE;
    TECHDATA::weapons[WEAPON_MERCULITE_MISSILE].max_damage = 20;
    combat.missile[0].type = WEAPON_NUCLEAR_MISSILE;
    combat.missile[0].owner = game::owner_slot{0};
    combat.missile[1].type = WEAPON_MERCULITE_MISSILE;
    combat.missile[1].owner = game::owner_slot{0};

    DOCTEST_CHECK(CMBTAI::Will_Missile_Do_Damage(combat, world, 1, 1) == 1);
}

DOCTEST_TEST_CASE("overloaded launched missile can penetrate shields") {
    auto combat_storage = Make_Test_Combat();
    auto& combat = *combat_storage;
    game::s_game_state world;
    TEST_EXPECTED_DAMAGE::Reset_();
    TECHDATA::weapons[WEAPON_NUCLEAR_MISSILE].type = WEAPON_TYPE_MISSILE;
    TECHDATA::weapons[WEAPON_NUCLEAR_MISSILE].max_damage = 10;
    TECHDATA::shields[0].shield_class = 12;
    combat.combat_data[1].shield_type = 0;
    combat.combat_data[1].shield_current_hits = 1;
    combat.missile[0].type = WEAPON_NUCLEAR_MISSILE;
    combat.missile[0].owner = game::owner_slot{0};
    combat.missile[0].specials = WEAPON_MOD_FLAG_OVERLOADED;
    MOX::ordnance_bonus[0] = 100;
    DOCTEST_CHECK(CMBTAI::Will_Missile_Do_Damage(combat, world, 1, 0) == 1);
}

DOCTEST_TEST_CASE("Hard Shields stop inherent Shield Piercing in expected damage") {
    auto combat_storage = Make_Test_Combat();
    auto& combat = *combat_storage;
    game::s_game_state world;
    TEST_EXPECTED_DAMAGE::Reset_();
    TECHDATA::weapons[WEAPON_NUCLEAR_MISSILE].type = WEAPON_TYPE_MISSILE;
    TECHDATA::weapons[WEAPON_NUCLEAR_MISSILE].natural_mods =
        WEAPON_NATURAL_FLAG_IGNORES_SHIELDS;
    TECHDATA::weapons[WEAPON_NUCLEAR_MISSILE].max_damage = 12;
    TECHDATA::shields[0].shield_class = 10;
    combat.combat_data[1].shield_type = 0;
    combat.combat_data[1].shield_current_hits = 1;
    MOX::ordnance_bonus[10] = 100;
    has_hard_shields = true;

    DOCTEST_CHECK(CMBTAI::Expected_Missile_Damage(combat, world,
                      1, WEAPON_NUCLEAR_MISSILE, 1, 0, game::owner_slot{10}) == 0);

    TECHDATA::weapons[WEAPON_NUCLEAR_MISSILE].natural_mods = 0;
    DOCTEST_CHECK(CMBTAI::Expected_Missile_Damage(combat, world,
                      1,
                      WEAPON_NUCLEAR_MISSILE,
                      1,
                      WEAPON_MOD_FLAG_SHIELD_PIERCING,
                      game::owner_slot{10}) == 0);
}

DOCTEST_TEST_CASE("armor-bypassing beams have no expected planetary damage") {
    auto combat_storage = Make_Test_Combat();
    auto& combat = *combat_storage;
    game::s_game_state world;
    TEST_EXPECTED_DAMAGE::Reset_();
    best_ship_shield = 0;
    combat.combat_data[0].owner = game::owner_slot{0};
    MOX::ordnance_bonus[0] = 100;
    combat.combat_data[0].weapons[0].weapon_id = WEAPON_LASER_CANNON;
    TECHDATA::weapons[WEAPON_LASER_CANNON].type = WEAPON_TYPE_BEAM;
    TECHDATA::weapons[WEAPON_LASER_CANNON].min_damage = 10;
    TECHDATA::weapons[WEAPON_LASER_CANNON].max_damage = 10;

    DOCTEST_CHECK(CMBTAI::Expected_Beam_Bomb_Damage(combat, world,
                      0, 0, 0, 1, 1, TARGET_TYPE_SHIP) > 0);

    TECHDATA::weapons[WEAPON_LASER_CANNON].natural_mods =
        WEAPON_NATURAL_FLAG_IGNORES_ARMOR_STRUCTURE;
    DOCTEST_CHECK(CMBTAI::Expected_Beam_Bomb_Damage(combat, world,
                      0, 0, 0, 1, 1, TARGET_TYPE_SHIP) == 0);
}

DOCTEST_TEST_CASE("expected beam damage retains configured unsigned words") {
    auto combat_storage = Make_Test_Combat();
    auto& combat = *combat_storage;
    game::s_game_state world;
    TEST_EXPECTED_DAMAGE::Reset_();
    combat.combat_data[0].owner = game::owner_slot{0};
    MOX::ordnance_bonus[0] = 100;
    combat.combat_data[0].weapons[0].weapon_id = WEAPON_LASER_CANNON;
    TECHDATA::weapons[WEAPON_LASER_CANNON].type = WEAPON_TYPE_BEAM;
    TECHDATA::weapons[WEAPON_LASER_CANNON].min_damage = UINT16_MAX;
    TECHDATA::weapons[WEAPON_LASER_CANNON].max_damage = UINT16_MAX;

    DOCTEST_CHECK(CMBTAI::Expected_Beam_Bomb_Damage(combat, world,
                      0, 0, 1, 1, 1, TARGET_TYPE_SHIP) == UINT16_MAX);
}

DOCTEST_TEST_CASE("only the three standard torpedoes are unshootable") {
    auto combat_storage = Make_Test_Combat();
    auto& combat = *combat_storage;
    game::s_game_state world;
    TEST_EXPECTED_DAMAGE::Reset_();
    const int16_t unshootable_torpedoes[] = {
        WEAPON_ANTI_MATTER_TORP,
        WEAPON_PROTON_TORPEDO,
        WEAPON_PLASMA_TORPEDO,
    };
    MOX::ordnance_bonus[0] = 100;

    for (const int16_t weapon_id : unshootable_torpedoes) {
        TECHDATA::weapons[weapon_id].type = WEAPON_TYPE_TORPEDO;
        TECHDATA::weapons[weapon_id].max_damage = 300;
        combat.missile[0].type = weapon_id;
        combat.missile[0].owner = game::owner_slot{0};

        DOCTEST_CHECK(CMBTAI::Will_Missile_Do_Damage(combat, world, 1, 0) == 0);
    }
}

DOCTEST_TEST_CASE("Dragon Breath remains a shootable torpedo threat") {
    auto combat_storage = Make_Test_Combat();
    auto& combat = *combat_storage;
    game::s_game_state world;
    TEST_EXPECTED_DAMAGE::Reset_();
    TECHDATA::weapons[WEAPON_DRAGON_BREATH].type = WEAPON_TYPE_TORPEDO;
    TECHDATA::weapons[WEAPON_DRAGON_BREATH].max_damage = 300;
    combat.missile[0].type = WEAPON_DRAGON_BREATH;
    combat.missile[0].owner = game::owner_slot{0};
    MOX::ordnance_bonus[0] = 100;

    DOCTEST_CHECK(CMBTAI::Will_Missile_Do_Damage(combat, world, 1, 0) == 1);
}

DOCTEST_TEST_CASE("fighter threat follows the maximum damage clip setting") {
    auto combat_storage = Make_Test_Combat();
    auto& combat = *combat_storage;
    game::s_game_state world;
    struct s_case {
        uint8_t clip_damage;
        int16_t expected_threat;
    };
    const s_case cases[] = {
        {0, 1},
        {1, 0},
    };

    for (const s_case& value : cases) {
        TEST_EXPECTED_DAMAGE::Reset_();
        CMBTFIRE::fighter_beam_no_plus_one = value.clip_damage;
        TECHDATA::weapons[WEAPON_INTERCEPTOR].type = WEAPON_TYPE_FIGHTER;
        TECHDATA::weapons[WEAPON_LASER_CANNON].type = WEAPON_TYPE_BEAM;
        TECHDATA::weapons[WEAPON_LASER_CANNON].max_damage = 10;
        TECHDATA::shields[0].shield_class = 10;
        combat.combat_data[1].shield_type = 0;
        combat.combat_data[1].shield_current_hits = 1;
        MOX::fighter_beam_type[0] = WEAPON_LASER_CANNON;
        combat.missile[0].type = WEAPON_INTERCEPTOR;
        combat.missile[0].owner = game::owner_slot{0};
        MOX::ordnance_bonus[0] = 100;

        DOCTEST_CHECK(CMBTAI::Will_Missile_Do_Damage(combat, world, 1, 0) ==
            value.expected_threat);
    }
}

DOCTEST_TEST_CASE("fighter threat applies point defense before ordnance") {
    auto combat_storage = Make_Test_Combat();
    auto& combat = *combat_storage;
    game::s_game_state world;
    TEST_EXPECTED_DAMAGE::Reset_();
    CMBTFIRE::fighters_use_point_defense = 1;
    CMBTFIRE::fighter_beam_no_plus_one = 1;
    CMBTFIRE::mount_dmg[CMBTFIRE::HIGH_ENERGY_FOCUS_ABSENT].pd = 50;
    TECHDATA::weapons[WEAPON_INTERCEPTOR].type = WEAPON_TYPE_FIGHTER;
    TECHDATA::weapons[WEAPON_LASER_CANNON].type = WEAPON_TYPE_BEAM;
    TECHDATA::weapons[WEAPON_LASER_CANNON].max_damage = 3;
    TECHDATA::shields[0].shield_class = 2;
    combat.combat_data[1].shield_type = 0;
    combat.combat_data[1].shield_current_hits = 1;
    MOX::fighter_beam_type[0] = WEAPON_LASER_CANNON;
    combat.missile[0].type = WEAPON_INTERCEPTOR;
    combat.missile[0].owner = game::owner_slot{0};
    MOX::ordnance_bonus[0] = 150;

    DOCTEST_CHECK(CMBTAI::Will_Missile_Do_Damage(combat, world, 1, 0) == 1);
}

DOCTEST_TEST_CASE("fighter expected damage retains the 1.50 absorber exception") {
    auto combat_storage = Make_Test_Combat();
    auto& combat = *combat_storage;
    game::s_game_state world;
    TEST_EXPECTED_DAMAGE::Reset_();
    TECHDATA::weapons[WEAPON_BOMBER].type = WEAPON_TYPE_FIGHTER;
    TECHDATA::weapons[WEAPON_NUCLEAR_BOMB].max_damage = 20;
    MOX::fighter_bomb_type[0] = WEAPON_NUCLEAR_BOMB;
    MOX::ordnance_bonus[0] = 100;
    has_energy_absorber = true;

    DOCTEST_CHECK(CMBTAI::Expected_Missile_Damage(combat, world,
                      1, WEAPON_BOMBER, 1, 0, game::owner_slot{0}) == 40);
}

DOCTEST_TEST_CASE("fighter expected damage retains the 1.50 Shield Piercing exception") {
    auto combat_storage = Make_Test_Combat();
    auto& combat = *combat_storage;
    game::s_game_state world;
    TEST_EXPECTED_DAMAGE::Reset_();
    TECHDATA::weapons[WEAPON_BOMBER].type = WEAPON_TYPE_FIGHTER;
    TECHDATA::weapons[WEAPON_NUCLEAR_BOMB].max_damage = 5;
    TECHDATA::shields[0].shield_class = 10;
    combat.combat_data[1].shield_type = 0;
    combat.combat_data[1].shield_current_hits = 1;
    MOX::fighter_bomb_type[0] = WEAPON_NUCLEAR_BOMB;
    MOX::ordnance_bonus[0] = 100;

    DOCTEST_CHECK(CMBTAI::Expected_Missile_Damage(combat, world,
                      1,
                      WEAPON_BOMBER,
                      1,
                      WEAPON_MOD_FLAG_SHIELD_PIERCING,
                      game::owner_slot{0}) == 0);
}

DOCTEST_TEST_CASE("1.50 expected damage keeps Enveloping against planets") {
    auto combat_storage = Make_Test_Combat();
    auto& combat = *combat_storage;
    game::s_game_state world;
    TEST_EXPECTED_DAMAGE::Reset_();
    TECHDATA::weapons[WEAPON_NUCLEAR_MISSILE].type = WEAPON_TYPE_MISSILE;
    TECHDATA::weapons[WEAPON_NUCLEAR_MISSILE].max_damage = 10;
    MOX::ordnance_bonus[10] = 100;
    CMBTFIRE::planet_non_enveloping = 1;

    DOCTEST_CHECK(CMBTAI::Expected_Missile_Damage(combat, world,
                      0,
                      WEAPON_NUCLEAR_MISSILE,
                      1,
                      WEAPON_MOD_FLAG_ENVELOPING,
                      game::owner_slot{10}) == 40);
}

DOCTEST_TEST_CASE("cloak prediction applies the configured missile miss percentage") {
    auto combat_storage = Make_Test_Combat();
    auto& combat = *combat_storage;
    game::s_game_state world;
    TEST_EXPECTED_DAMAGE::Reset_();
    TECHDATA::weapons[WEAPON_NUCLEAR_MISSILE].type = WEAPON_TYPE_MISSILE;
    TECHDATA::weapons[WEAPON_NUCLEAR_MISSILE].max_damage = 100;
    combat.combat_data[1].special_status_flag = 1;
    MOX::ordnance_bonus[10] = 100;
    CMBTMIS::missile_defense.cloaking_device_missile_miss_percent = 30;

    DOCTEST_CHECK(CMBTAI::Expected_Missile_Damage(combat, world,
                      1, WEAPON_NUCLEAR_MISSILE, 1, 0, game::owner_slot{10}) == 70);
}

DOCTEST_TEST_CASE("1.50 special expected damage retains negative estimates") {
    auto combat_storage = Make_Test_Combat();
    auto& combat = *combat_storage;
    game::s_game_state world;
    TEST_EXPECTED_DAMAGE::Reset_();
    target_is_legal = true;
    TECHDATA::weapons[WEAPON_PLASMA_WEB].type = WEAPON_TYPE_SPECIAL;
    TECHDATA::weapons[WEAPON_PLASMA_WEB].min_damage = 5;
    TECHDATA::weapons[WEAPON_PLASMA_WEB].max_damage = 5;
    TECHDATA::shields[0].shield_class = 10;
    combat.combat_data[0].weapons[0].weapon_id = WEAPON_PLASMA_WEB;
    combat.combat_data[0].weapons[0].count = 1;
    combat.combat_data[1].shield_type = 0;
    combat.combat_data[1].shield_current_hits = 1;

    DOCTEST_CHECK(CMBTAI::Expected_Weapon_Damage(combat, world,
                      0, 0, 1, TARGET_TYPE_SHIP, 0) == -20);
}

DOCTEST_TEST_CASE("nebula disables ordinary shields in missile prediction") {
    auto combat_storage = Make_Test_Combat();
    auto& combat = *combat_storage;
    game::s_game_state world;
    TEST_EXPECTED_DAMAGE::Reset_();
    TECHDATA::weapons[WEAPON_NUCLEAR_MISSILE].type = WEAPON_TYPE_MISSILE;
    TECHDATA::weapons[WEAPON_NUCLEAR_MISSILE].max_damage = 10;
    TECHDATA::shields[0].shield_class = 15;
    combat.combat_data[1].shield_type = 0;
    combat.combat_data[1].shield_current_hits = 1;
    combat.missile[0].type = WEAPON_NUCLEAR_MISSILE;
    combat.missile[0].owner = game::owner_slot{0};
    combat.missile[0].specials = 0;
    MOX::ordnance_bonus[0] = 100;
    MOX::in_nebula_flag = 1;

    DOCTEST_CHECK(CMBTAI::Will_Missile_Do_Damage(combat, world, 1, 0) == 1);

    struct_::Set_Bit_Field(combat.combat_data[1].special_device_flags, SPECIAL_HARD_SHIELDS);
    DOCTEST_CHECK(CMBTAI::Will_Missile_Do_Damage(combat, world, 1, 0) == 0);
}

DOCTEST_TEST_CASE("expected missile damage applies absorber before MIRV") {
    auto combat_storage = Make_Test_Combat();
    auto& combat = *combat_storage;
    game::s_game_state world;
    TEST_EXPECTED_DAMAGE::Reset_();
    TECHDATA::weapons[WEAPON_NUCLEAR_MISSILE].type = WEAPON_TYPE_MISSILE;
    TECHDATA::weapons[WEAPON_NUCLEAR_MISSILE].max_damage = 10;
    combat.combat_data[1].shield_current_hits = 0;
    combat.combat_data[1].tac_val_evade = 0;
    MOX::ordnance_bonus[10] = 100;
    has_energy_absorber = true;
    DOCTEST_CHECK(CMBTAI::Expected_Missile_Damage(combat, world,
                      1,
                      WEAPON_NUCLEAR_MISSILE,
                      1,
                      WEAPON_MOD_FLAG_MIRV,
                      game::owner_slot{10}) == 32);
}

DOCTEST_TEST_CASE("heavy fighter threat checks each beam and bomb payload") {
    auto combat_storage = Make_Test_Combat();
    auto& combat = *combat_storage;
    game::s_game_state world;
    TEST_EXPECTED_DAMAGE::Reset_();
    TECHDATA::weapons[WEAPON_HEAVY_FIGHTER].type = WEAPON_TYPE_FIGHTER;
    TECHDATA::weapons[WEAPON_LASER_CANNON].type = WEAPON_TYPE_BEAM;
    TECHDATA::weapons[WEAPON_LASER_CANNON].max_damage = 5;
    TECHDATA::weapons[WEAPON_NUCLEAR_BOMB].type = WEAPON_TYPE_BOMB;
    TECHDATA::weapons[WEAPON_NUCLEAR_BOMB].max_damage = 20;
    TECHDATA::shields[0].shield_class = 10;
    combat.combat_data[1].shield_type = 0;
    combat.combat_data[1].shield_current_hits = 1;
    MOX::fighter_beam_type[0] = WEAPON_LASER_CANNON;
    MOX::fighter_bomb_type[0] = WEAPON_NUCLEAR_BOMB;
    combat.missile[0].type = WEAPON_HEAVY_FIGHTER;
    combat.missile[0].owner = game::owner_slot{0};
    MOX::ordnance_bonus[0] = 100;
    DOCTEST_CHECK(CMBTAI::Will_Missile_Do_Damage(combat, world, 1, 0) == 1);

    TECHDATA::weapons[WEAPON_LASER_CANNON].max_damage = 20;
    TECHDATA::weapons[WEAPON_NUCLEAR_BOMB].max_damage = 5;
    DOCTEST_CHECK(CMBTAI::Will_Missile_Do_Damage(combat, world, 1, 0) == 1);
}

DOCTEST_TEST_CASE("simulated movement restores missile bearing") {
    game::s_game owner;
    Bind_Combat_Buffers(owner.Combat());
    TEST_MISSILE_BEARING::Reset_(owner.Combat());

    int16_t destination_x = 40;
    int16_t destination_y = 0;
    int16_t destination_facing = 0;
    CMBTMOV1::Test_Move_Until_Impact(owner,
        0, &destination_x, &destination_y, &destination_facing);

    DOCTEST_CHECK((owner.Combat().missile[0].x == 100));
    DOCTEST_CHECK((owner.Combat().missile[0].y == 50));
    DOCTEST_CHECK((owner.Combat().missile[0].travel_dist == 60));
    DOCTEST_CHECK(owner.Combat().missile[0].facing_dir == 3);
}

DOCTEST_TEST_CASE("simulated movement steps do not depend on the animation speed") {
    game::s_game owner;
    Bind_Combat_Buffers(owner.Combat());
    const int16_t settings[][2] = {
        {0, 0},
        {1, 0},
        {0, 1},
    };

    for (const auto& setting : settings) {
        TEST_MISSILE_BEARING::Reset_(owner.Combat());
        MOX::speedx2_flag = setting[0];
        MOX::net_flag = setting[1];
        last_interpolation_step = 0;

        int16_t destination_x = 40;
        int16_t destination_y = 0;
        int16_t destination_facing = 0;
        CMBTMOV1::Test_Move_Until_Impact(owner,
            0, &destination_x, &destination_y, &destination_facing);

        DOCTEST_CHECK(last_interpolation_step == 2);
    }
}
