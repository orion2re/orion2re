#include "pch.h"
#include "../fixtures/ship_rows.h"

#include "game/boarding.h"
#include "game/techdata.h"

namespace {
    s_combat_data combat_data[2];
    s_missile missiles[1];
    auto ships = []() {
        auto rows = test_ships::Rows(game::current_state);
        rows.resize(2);
        return rows;
    }();
    auto& players = game::current_state.players;
    int16_t killed_officer;
    int16_t pooled_officer;
    int16_t raid_choice_idx;
    int16_t fixed_raid_choice;
    int16_t combat_shield_max;
    int16_t boarding_attacker_bonus;
    int16_t boarding_defender_bonus;
    int16_t boarding_attacker_strength;
    int16_t boarding_defender_strength;
    invasion::s_ground_combat_roll_caps capture_roll_caps;
    std::vector<uint32_t> random_bounds;
    uint32_t capture_random_value;
    int16_t paragraph_values[8];
    std::string last_raid_message;
    bool last_result_was_timed;
    int boarding_init_count;
    int16_t boarding_popup_action;
    int16_t boarding_popup_marines;
    int warning_count;
    char last_warning[80];
    int network_message_count;
    s_net_tactical_combat_message last_network_message;
    int network_wait_count;
    char weapon_names[8][1024] = {
        "Weapon zero with a deliberately long raid report name",
        "Weapon one with a deliberately long raid report name",
        "Weapon two with a deliberately long raid report name",
        "Weapon three with a deliberately long raid report name",
        "Weapon four with a deliberately long raid report name",
        "Weapon five with a deliberately long raid report name",
        "Weapon six with a deliberately long raid report name",
        "Weapon seven with a deliberately long raid report name"
    };
    char weapon_plural_names[8][1024] = {
        "Weapon zeroes with a deliberately long raid report name",
        "Weapon ones with a deliberately long raid report name",
        "Weapon twos with a deliberately long raid report name",
        "Weapon threes with a deliberately long raid report name",
        "Weapon fours with a deliberately long raid report name",
        "Weapon fives with a deliberately long raid report name",
        "Weapon sixes with a deliberately long raid report name",
        "Weapon sevens with a deliberately long raid report name"
    };
    char special_names[8][1024] = {
        "Special device zero with a deliberately long raid report name",
        "Special device one with a deliberately long raid report name",
        "Special device two with a deliberately long raid report name",
        "Special device three with a deliberately long raid report name",
        "Special device four with a deliberately long raid report name",
        "Special device five with a deliberately long raid report name",
        "Special device six with a deliberately long raid report name",
        "Special device seven final marker"
    };
}

namespace TEST_BOARDING {
    void Reset_() {
        game::current_combat.combat_data = ::combat_data;
        game::current_combat.missile = missiles;
        memset(combat_data, 0, sizeof(combat_data));
        memset(missiles, 0, sizeof(missiles));
        MOX::combat_init = 0;
        ships.assign(2, s_ship_data{});
        players = ::player_roster::Make_Roster();
        game::current_state = game::s_game_state{};
        ships.resize(2);
        ship_slots::Resize(game::current_state, 2);
        game::current_state.next_ship_id = 90002;
        memset(MOX::crew_data, 0, sizeof(MOX::crew_data));
        memset(TECHDATA::hull_data, 0, sizeof(TECHDATA::hull_data));
        memset(TECHDATA::specials, 0, sizeof(TECHDATA::specials));
        memset(TECHDATA::weapons, 0, sizeof(TECHDATA::weapons));
        for (s_combat_data& ship : combat_data) {
            ship.officer_id = game::NO_LEADER;
            ship.ship_id = game::NO_SHIP;
            ship.stasis_source_idx = COMBAT_SHIP_NONE;
            ship.black_hole_source_idx = COMBAT_SHIP_NONE;
        }
        for (size_t row = 0; row < ships.size(); ++row) {
            ships.Set_Key_At_Row(row, game::id_ship{90000u + static_cast<uint32_t>(row)});
            auto& ship = ships[row];
            ship.officer_id = game::NO_LEADER;
        }
        memset(MOX::ship_turn_order, -1, sizeof(MOX::ship_turn_order));
        MOX::ship_turn_order[0] = -10;
        MOX::attacking_faction = factions::From_Legacy(0);
        MOX::defending_faction = factions::From_Legacy(1);
        MOX::combat_total_ship_count = 2;
        MOX::auto_combat = 0;
        MOX::auto_combat_flag[0] = 0;
        MOX::auto_combat_flag[1] = 0;
        MOX::net_flag = 0;
        MOX::super_fast_flag = 0;
        MOX::in_nebula_flag = 0;
        killed_officer = -1;
        pooled_officer = -1;
        raid_choice_idx = 0;
        fixed_raid_choice = -1;
        combat_shield_max = 0;
        boarding_attacker_bonus = 0;
        boarding_defender_bonus = 0;
        boarding_attacker_strength = 100;
        boarding_defender_strength = 0;
        capture_roll_caps = {};
        random_bounds.clear();
        capture_random_value = 0;
        memset(paragraph_values, 0, sizeof(paragraph_values));
        last_raid_message.clear();
        last_result_was_timed = false;
        boarding_init_count = 0;
        boarding_popup_action = 0;
        boarding_popup_marines = 0;
        warning_count = 0;
        last_warning[0] = '\0';
        network_message_count = 0;
        last_network_message = {};
        network_wait_count = 0;
        BOARDING::telepathic_multiple_capture = 0;
        BOARDING::kill_excess_marines_after_capture = 0;
        BOARDING::board_in_black_hole = 1;
        BOARDING::board_range = {3, 12};
        BOARDING::boarding.damper_survival_divisor = 3;
        BOARDING::boarding.auto_close_results = 0;
        BOARDING::boarding.raid_damage_per_marine = 50;
        BOARDING::boarding.raid_items_per_marine = 2;
        BOARDING::boarding.raid_roll_random_bonus = invasion::classic_ground_combat_roll_caps;
        BOARDING::boarding.capture_roll_random_bonus = invasion::classic_ground_combat_roll_caps;
        BOARDING::boarding.raid_component_damage_margin = 20;
        BOARDING::boarding.raid_defender_casualty_margin = 50;
        BOARDING::boarding.raid_attacker_casualty_margin = 50;
        CMBTFIR2::combat_bonus = {
            50, 20, 0, 10, 20, 50, 100, 0, 80, 80, 10, 30, 15,
        };
        CMBTFIR2::quantum_detonator.explode_chance = 6;
    }

    int16_t Killed_Officer_() {
        return killed_officer;
    }

    int16_t Pooled_Officer_() {
        return pooled_officer;
    }

    void Set_Combat_Shield_Max_(int16_t value) {
        combat_shield_max = value;
    }

    void Set_Raid_Choice_(int16_t value) {
        fixed_raid_choice = value;
    }

    int Raid_Selection_Count_() {
        return raid_choice_idx;
    }

    void Set_Boarding_Strengths_(int16_t attacker, int16_t defender) {
        boarding_attacker_strength = attacker;
        boarding_defender_strength = defender;
    }

    const std::vector<uint32_t>& Random_Bounds_() {
        return random_bounds;
    }

    invasion::s_ground_combat_roll_caps Capture_Roll_Caps_() {
        return capture_roll_caps;
    }

    void Prepare_Long_Raid_() {
        static const char* item_names[8] = {
            "zero", "one", "two", "three", "four", "five", "six", "seven",
        };
        static const char* plural_item_names[8] = {
            "zeroes", "ones", "twos", "threes", "fours", "fives", "sixes", "sevens",
        };

        combat_data[0].owner = factions::From_Legacy(0);
        combat_data[1].owner = factions::From_Legacy(1);
        strlcpy(combat_data[1].name, "Target", sizeof(combat_data[1].name));
        combat_data[1].drive_current_hits = 100;
        combat_data[1].computer_current_hits = 100;
        combat_data[1].shield_current_hits = 100;

        players[0].objectives = PLAYER_OBJECTIVE_HUMAN;
        players[1].objectives = PLAYER_OBJECTIVE_HUMAN;

        for (int i = 0; i < 8; ++i) {
            snprintf(
                weapon_names[i],
                sizeof(weapon_names[i]),
                "Weapon %s with a deliberately long raid report name",
                item_names[i]);
            snprintf(
                weapon_plural_names[i],
                sizeof(weapon_plural_names[i]),
                "Weapon %s with a deliberately long raid report name",
                plural_item_names[i]);
            snprintf(
                special_names[i],
                sizeof(special_names[i]),
                i == 7
                    ? "Special device %s final marker"
                    : "Special device %s with a deliberately long raid report name",
                item_names[i]);
            combat_data[1].weapons[i].weapon_id = (uint16_t)(i + 1);
            combat_data[1].weapons[i].count = 1;
            combat_data[1].weapon_hits[i] = 100;
            combat_data[1].weapon_hits_per_unit[i] = 100;
            combat_data[1].weapon_total_hits[i] = 100;
            combat_data[1].special_hits[i] = i == 0 ? 200 : 10;
            combat_data[1].special_device_hits[i] = combat_data[1].special_hits[i];
            struct_::Set_Bit_Field(combat_data[1].special_device_flags, i + 1);

            TECHDATA::weapons[i + 1].name = weapon_names[i];
            TECHDATA::weapons[i + 1].name_plural = weapon_plural_names[i];
            TECHDATA::specials[i + 1].name = special_names[i];
        }
    }

    void Prepare_Oversized_Raid_() {
        Prepare_Long_Raid_();

        for (int i = 0; i < 8; ++i) {
            memset(weapon_names[i], 'a' + i, sizeof(weapon_names[i]) - 1);
            weapon_names[i][sizeof(weapon_names[i]) - 1] = '\0';
            memset(weapon_plural_names[i], 'k' + i, sizeof(weapon_plural_names[i]) - 1);
            weapon_plural_names[i][sizeof(weapon_plural_names[i]) - 1] = '\0';
            memset(special_names[i], 'A' + i, sizeof(special_names[i]) - 1);
            special_names[i][sizeof(special_names[i]) - 1] = '\0';
        }
        strlcpy(
            &special_names[7][sizeof(special_names[7]) - 40],
            "oversized raid report final marker",
            40);
    }

    const char* Last_Raid_Message_() {
        return last_raid_message.c_str();
    }

    int16_t Boarding_Attacker_Bonus_() {
        return boarding_attacker_bonus;
    }

    int16_t Boarding_Defender_Bonus_() {
        return boarding_defender_bonus;
    }

    int16_t Paragraph_Value_(int16_t index) {
        return paragraph_values[index];
    }

    bool Last_Result_Was_Timed_() {
        return last_result_was_timed;
    }

    void Set_Random_Value_(uint32_t value) {
        capture_random_value = value;
    }

    int Boarding_Init_Count_() {
        return boarding_init_count;
    }

    void Set_Boarding_Popup_(int16_t action, int16_t marines) {
        boarding_popup_action = action;
        boarding_popup_marines = marines;
    }

    int Warning_Count_() {
        return warning_count;
    }

    const char* Last_Warning_() {
        return last_warning;
    }

    int Network_Message_Count_() {
        return network_message_count;
    }

    const s_net_tactical_combat_message& Last_Network_Message_() {
        return last_network_message;
    }

    int Network_Wait_Count_() {
        return network_wait_count;
    }
}

namespace MOX {
    uint16_t combat_init;

    int16_t cur_ptr;
    int16_t cur_combat_x;
    int16_t cur_combat_y;
    int16_t board_flag;
    int16_t net_flag;
    game::id_player net_destination = game::NO_PLAYER;

    int16_t auto_combat;
    int16_t auto_combat_flag[2];
    int16_t super_fast_flag;
    int16_t in_nebula_flag;
    int16_t ordnance_bonus[15];
    uint16_t apply_damage_to_planet;
    s_crew_data crew_data[CREW_QUALITY_COUNT];
} // namespace MOX

namespace OFFICER {
    int16_t Owned_Officer_Level(const game::s_game_state&, game::id_leader leader) {
        return Owned_Officer_Level(leader);
    }
    void __cdecl Kill_Officer(game::id_leader officer) {
        killed_officer = leader_slots::Encode(officer);
    }
    void Kill_Officer(game::s_game_state&, game::id_leader officer) { Kill_Officer(officer); }

    void __cdecl Move_Officer_To_Pool(game::id_leader officer) {
        pooled_officer = leader_slots::Encode(officer);
    }
    void Move_Officer_To_Pool(game::s_game_state&, game::id_leader officer) { Move_Officer_To_Pool(officer); }

    int16_t __cdecl Owned_Officer_Level(game::id_leader) {
        return 0;
    }
}

namespace COMBINIT {
    int16_t __cdecl Does_Combat_Ship_Have_Special(int16_t ship_idx, int16_t special_id) {
        return Has_Operational_Combat_Special(MOX::combat_data[ship_idx], special_id);
    }

    bool Has_Operational_Combat_Special(const s_combat_data& ship, int16_t special_id) {
        const uint8_t mask = (uint8_t)(1u << (special_id % 8));
        return (ship.special_device_flags[special_id / 8] & mask) != 0 &&
               (ship.special_device_damage_flags[special_id / 8] & mask) == 0;
    }

    int16_t __cdecl Calc_Combat_Shield_Max(int16_t) {
        return combat_shield_max;
    }

    int16_t Calc_Combat_Shield_Max(const s_combat_data&, int16_t, bool) { return combat_shield_max; }

    void __cdecl Ship_Center_Offsets(int16_t, int16_t* x, int16_t* y) {
        *x = 0;
        *y = 0;
    }

    void Ship_Center_Offsets(const game::s_game_state&, const game::s_combat_context&, int16_t i, int16_t* x, int16_t* y) {
        Ship_Center_Offsets(i, x, y);
    }
}

namespace CMBTFIRE {
    void Retarget_Missiles_Aimed_At(const game::s_game_state&, game::s_combat_context&, int16_t) {}

    void Destroy_Ship(game::s_game&, int16_t, int16_t, int16_t, int16_t) {
    }

    void __cdecl Retarget_Missiles_Aimed_At(int16_t) {
    }

    int16_t __cdecl Is_Combat_Ship_Dead(int16_t) {
        return 0;
    }

    void __cdecl Remove_Stasis_Beam(int16_t) {
    }

    int16_t __cdecl Facing_Shield(int16_t) {
        return 0;
    }

    int16_t __cdecl Does_Combat_Planet_Have_Defenses() {
        return 0;
    }
}

namespace game_random {
    uint32_t Random(game::s_game_state&, uint32_t bound) { return Random(bound); }

    uint32_t __cdecl Random(uint32_t bound) {
        random_bounds.push_back(bound);
        return std::min(capture_random_value, bound);
    }

    uint32_t __cdecl Get_Random_Seed() {
        return 0;
    }
}

namespace invasion {
    void Get_Boarding_Info(const game::s_game_state&,
        game::owner_slot,
        int16_t,
        int16_t attacker_bonus,
        game::owner_slot,
        int16_t,
        int16_t defender_bonus,
        s_invasion_side_info* side_a,
        s_invasion_side_info* side_b) {
        boarding_attacker_bonus = attacker_bonus;
        boarding_defender_bonus = defender_bonus;
        memset(side_a, 0, sizeof(*side_a));
        memset(side_b, 0, sizeof(*side_b));
        side_a->unit_strengths[1] = boarding_attacker_strength;
        side_b->unit_strengths[1] = boarding_defender_strength;
        side_a->combat_modifiers.difficulty_bonus = 2;
        side_b->combat_modifiers.difficulty_bonus = 2;
    }

    void Ground_Combat_Round(
        game::s_game_state&,
        s_invasion_side_info* attacker,
        s_invasion_side_info* defender,
        s_ground_combat_roll_caps roll_caps) {
        capture_roll_caps = roll_caps;
        attacker->round_killed_unit_type = -1;
        defender->round_killed_unit_type = UNIT_MARINES;
    }
}

namespace FMTPARA {
    void __cdecl Set_Paragraph_Sint_Pointer(uint16_t index, void* value) {
        paragraph_values[index] = *(int16_t*)value;
    }
}

namespace RUSS {
    std::optional<uint32_t> Choose_Weighted_Index_U16(game::s_game_state& world, const uint16_t* weights, uint32_t count) {
        return static_cast<uint32_t>(Get_Weighted_Choice_Short(world, weights, static_cast<int16_t>(count)));
    }
    int16_t Get_Weighted_Choice_Short(game::s_game_state&, const uint16_t*, int16_t) {
        static const int16_t choices[20] = {
            2, 3, 4, 5, 6, 7, 8, 9,
            10, 11, 12, 13, 14, 15, 16, 17,
            0, 1, 10, 10
        };
        const int16_t choice = fixed_raid_choice >= 0
            ? fixed_raid_choice
            : choices[raid_choice_idx % 20];
        raid_choice_idx++;
        return choice;
    }
}

namespace KEN {
    void __cdecl Ken_Get_Text_Message(int32_t msg_index, char* buffer, int16_t message_arg) {
        const char* message = "";
        switch (msg_index) {
        case 21: message = "Computer "; break;
        case 42: message = "Raid on "; break;
        case 43: message = "Drive damaged\n"; break;
        case 44: message = "Shield "; break;
        case 45: message = "damaged\n"; break;
        case 46: message = "destroyed\n"; break;
        case 47: message = "No systems damaged\n"; break;
        case 92: message = "Attacker strength "; break;
        case 93: message = "Defender strength "; break;
        case 94: message = "attacking marine killed\n"; break;
        case 95: message = "attacking marines killed\n"; break;
        case 96: message = "defending marine killed\n"; break;
        case 97: message = "defending marines killed\n"; break;
        }
        strlcpy(buffer, message, (size_t)message_arg);
    }
}

namespace ERICNET {
    int __cdecl Mox_Play_Sound(int16_t) {
        return 0;
    }
}

namespace sound {
    void __cdecl Fadeout_Sound(int16_t, int8_t) {
    }
}

namespace CMBTDRW1 {
    void __cdecl Refresh_Combat_Screen_Full() {
    }

    int16_t __cdecl Relative_Bearing(int16_t, int16_t) {
        return 0;
    }

    int16_t Relative_Bearing(const game::s_game_state&, const game::s_combat_context&, int16_t, int16_t) {
        return 0;
    }

    int16_t Board_Popup(game::s_game&, int16_t, int16_t, char*, int16_t* marines) {
        boarding_init_count++;
        *marines = boarding_popup_marines;
        return boarding_popup_action;
    }
}

namespace CMBTMOV1 {
    bool __cdecl Ship_In_Black_Hole(int16_t ship_idx) {
        return MOX::combat_data[ship_idx].black_hole_source_idx != COMBAT_SHIP_NONE;
    }

    int8_t __cdecl Ship_Is_In_Stasis(int16_t ship_idx) {
        return MOX::combat_data[ship_idx].stasis_source_idx != COMBAT_SHIP_NONE;
    }

    void Wait_Until_Net_Opponent_Finished(game::s_game&, int16_t) {
        network_wait_count++;
    }
}

namespace CMBTSPEC {
    void Draw_Cloak(const game::s_game_state&, int16_t, int16_t) {
    }
}

namespace GENDRAW {
    void Warning_Box(game::s_game&, const char* message) {
        warning_count++;
        snprintf(last_warning, sizeof(last_warning), "%s", message);
    }
}

namespace palette {
    void __cdecl Refresh_Palette() {
    }
}

namespace NETMOX {
    void __cdecl Net_Debug_Log(const char*, ...) {
    }

    int32_t Mox_Send_Message(
        game::s_game&,
        int16_t,
        uint16_t message_type,
        void* message,
        uint32_t message_size
    ) {
        if (message_type == TACTICAL_NET_PACKET_ACTION &&
            message_size == sizeof(s_net_tactical_combat_message)) {
            const s_net_tactical_combat_message* combat_message =
                (const s_net_tactical_combat_message*)message;
            network_message_count++;
            last_network_message = *combat_message;
        }
        return 0;
    }
}

namespace special {
    int16_t __cdecl Range(int16_t x1, int16_t y1, int16_t x2, int16_t y2) {
        const int16_t dx = abs(x2 - x1);
        const int16_t dy = abs(y2 - y1);
        return dx > dy ? dx + dy / 2 : dy + dx / 2;
    }
}

namespace TEXTBOX {
    void Text_Box(game::s_game&, const char*, const char* message) {
        last_result_was_timed = false;
        last_raid_message = message;
    }

    void Timed_Text_Box(game::s_game&, const char*, const char* message, uint16_t) {
        last_result_was_timed = true;
        last_raid_message = message;
    }
}

namespace string {
    const char s_Newline[] = "\n";
}

namespace TECHDATA {
    s_tech_computer_data computers[COMPUTER_COUNT];
    s_tech_hull_data hull_data[HULL_CLASS_COUNT];
    s_tech_specials_data specials[SPECIAL_COUNT];
    s_tech_weapon_data weapons[WEAPON_COUNT];
}
