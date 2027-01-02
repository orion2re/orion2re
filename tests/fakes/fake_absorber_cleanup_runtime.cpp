#include "pch.h"
#include "../fixtures/ship_rows.h"

namespace {
    s_combat_data combat_data[2];
    int warning_count;
    int combat_refresh_count;
    std::string last_warning;
}

namespace TEST_ABSORBER_CLEANUP {
    void Reset_(game::s_combat_context& combat_state, game::s_game_state& world) {
        combat_state.combat_data = ::combat_data;
        memset(combat_data, 0, sizeof(combat_data));
        test_ships::Rows(world).assign(1, s_ship_data{.id = game::id_ship{90000}});
        ship_slots::Resize(world, 1);
        world.next_ship_id = 90001;
        combat_data[0].ship_id = game::NO_SHIP;
        combat_data[1].ship_id = game::id_ship{90000};
        memset(TECHDATA::hull_data, 0, sizeof(TECHDATA::hull_data));
        memset(TECHDATA::armor, 0, sizeof(TECHDATA::armor));
        memset(TECHDATA::specials, 0, sizeof(TECHDATA::specials));
        memset(TECHDATA::weapons, 0, sizeof(TECHDATA::weapons));
        combat_data[1].structure_max = 100;
        combat_data[1].drive_current_hits = 1;
        combat_data[1].ftl_type = 1;
        combat_data[1].size_class = HULL_CRUISER;
        TECHDATA::hull_data[HULL_CRUISER].drive_hp = 30;
        CMBTFIR2::ship_explosion = {5, 3};
        CMBTFIR2::systems_repair_percent = 50;
        COMBINIT::satellite_size_class_plus_one = 0;
        MOX::apply_damage_to_planet = 0;
        warning_count = 0;
        combat_refresh_count = 0;
        last_warning.clear();
    }

    void Set_Special_(int16_t ship_idx, int16_t special_id) {
        combat_data[ship_idx].special_device_flags[special_id / 8] |=
            (uint8_t)(1u << (special_id % 8));
    }

    int Warning_Count_() {
        return warning_count;
    }

    const char* Last_Warning_() {
        return last_warning.c_str();
    }

    int Combat_Refresh_Count_() {
        return combat_refresh_count;
    }
}

namespace MOX {
    int16_t in_nebula_flag;
    uint16_t apply_damage_to_planet;
}

namespace TECHDATA {
    s_tech_hull_data hull_data[HULL_CLASS_COUNT];
    s_tech_armor_data armor[ARMOR_COUNT];
    s_tech_specials_data specials[SPECIAL_COUNT];
    s_tech_weapon_data weapons[WEAPON_COUNT];
}

namespace DESIGN {
    int16_t __cdecl One_Weapon_Space_Without_M_Level(
        int16_t, int16_t, int16_t rack_type, int16_t) {
        return rack_type == 20 ? 60 : 20;
    }
}

namespace struct_ {
    int16_t __cdecl Test_Bit_Field(void* bit_field, uint16_t bit_index) {
        const uint8_t* bytes = static_cast<const uint8_t*>(bit_field);
        return (bytes[bit_index / 8] >> (bit_index % 8)) & 1;
    }

    void __cdecl Clear_Bit_Field(void* bit_field, uint16_t bit_index) {
        uint8_t* bytes = static_cast<uint8_t*>(bit_field);
        bytes[bit_index / 8] &= (uint8_t)~(1u << (bit_index % 8));
    }
}

namespace COMBINIT {
    int16_t __cdecl Does_Combat_Ship_Have_Special(
        game::s_combat_context& combat_state, int16_t ship_idx, int16_t special_id) {
        return Has_Operational_Combat_Special(combat_data[ship_idx], special_id);
    }

    bool Has_Operational_Combat_Special(const s_combat_data& ship, int16_t special_id) {
        uint8_t mask = (uint8_t)(1u << (special_id % 8));
        return (ship.special_device_flags[special_id / 8] & mask) != 0 &&
               (ship.special_device_damage_flags[special_id / 8] & mask) == 0;
    }

    int16_t Calc_Combat_Shield_Max(const s_combat_data&, int16_t, bool) {
        return 0;
    }
}

namespace INITSHIP {
    int16_t Get_Ship_Armor_Hits(const s_ship_data&) {
        return 0;
    }
}

namespace palette {
    void __cdecl Refresh_Palette() {
    }
}

namespace GENDRAW {
    void Warning_Box(game::s_game&, const char* message) {
        warning_count++;
        last_warning = message;
    }
}

namespace CMBTDRW1 {
    void Refresh_Combat_Screen_Full(game::s_game&) {
        combat_refresh_count++;
    }
}
