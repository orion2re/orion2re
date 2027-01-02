#include "pch.h"
#include "../fixtures/planet_roster.h"
#include "../fixtures/colony_roster.h"

#include <cstring>

namespace {
    s_combat_data combat_data[2];
    s_current_design current_design;
}

namespace TEST_SHIELD_TABLE {
    void Reset_(game::s_combat_context& combat_state, game::s_game_state& world) {
        memset(combat_data, 0, sizeof(combat_data));
        test_colonies::Reset(world, 1);
        memset(&current_design, 0, sizeof(current_design));
        memset(&MOX::settings, 0, sizeof(MOX::settings));
        test_planets::Reset(world, 1);
        world.players = ::player_roster::Make_Roster();
        combat_state.combat_data = ::combat_data;
        MOX::design = &current_design;
        test_planets::Reset(world, 1);

        combat_state.combat_total_ship_count = 0;
        combat_state.defending_faction = game::owner_slot{0};
        MOX::local_player = game::id_player{0};
        world.player_count = 1;
        MOX::in_nebula_flag = 0;
        COMBINIT::defenses_allowed_mods = {
            WEAPON_MOD_FLAG_HEAVY_MOUNT |
                WEAPON_MOD_FLAG_POINT_DEFENSE |
                WEAPON_MOD_FLAG_ARMOR_PIERCING |
                WEAPON_MOD_FLAG_CONTINUOUS |
                WEAPON_MOD_FLAG_NO_RANGE_DISSIPATION |
                WEAPON_MOD_FLAG_SHIELD_PIERCING |
                WEAPON_MOD_FLAG_AUTO_FIRE |
                WEAPON_MOD_FLAG_ENVELOPING,
            WEAPON_MOD_FLAG_HEAVY_MOUNT |
                WEAPON_MOD_FLAG_POINT_DEFENSE |
                WEAPON_MOD_FLAG_ARMOR_PIERCING |
                WEAPON_MOD_FLAG_CONTINUOUS |
                WEAPON_MOD_FLAG_NO_RANGE_DISSIPATION |
                WEAPON_MOD_FLAG_SHIELD_PIERCING |
                WEAPON_MOD_FLAG_AUTO_FIRE |
                WEAPON_MOD_FLAG_ENVELOPING,
            WEAPON_MOD_FLAG_HEAVY_MOUNT |
                WEAPON_MOD_FLAG_POINT_DEFENSE |
                WEAPON_MOD_FLAG_CONTINUOUS |
                WEAPON_MOD_FLAG_NO_RANGE_DISSIPATION |
                WEAPON_MOD_FLAG_AUTO_FIRE |
                WEAPON_MOD_FLAG_ENVELOPING,
            WEAPON_MOD_FLAG_NO_RANGE_DISSIPATION |
                WEAPON_MOD_FLAG_ENVELOPING |
                WEAPON_MOD_FLAG_ECCM |
                WEAPON_MOD_FLAG_HEAVILY_ARMORED |
                WEAPON_MOD_FLAG_FAST |
                WEAPON_MOD_FLAG_OVERLOADED,
        };
        COMBINIT::satellite_space_allocation = {26, 13, 12, 49};
        COMBINIT::reinforced_hull_multiplier = {3, 3};
        COMBINIT::antaran_fortress_armor_multiplier = 3;
        COMBINIT::planet = {};
        COMBINIT::satellite_size_class_plus_one = 0;
        DESIGN::arc_cost_and_space[DESIGN::WEAPON_ARC_MODIFIER_EXTENDED] =
            {25, 25};
        DESIGN::arc_cost_and_space[DESIGN::WEAPON_ARC_MODIFIER_ALL_ROUND] =
            {50, 50};
        DESIGN::miniaturization.cost[0] = 100;
        for (int category = 0;
             category < DESIGN::MINIATURIZATION_CATEGORY_COUNT; ++category) {
            DESIGN::miniaturization.space[category][0] = 1000;
        }

        const uint16_t multipliers[HULL_CLASS_COUNT] = {
            5, 10, 15, 20, 25, 35, 15, 20, 25
        };
        memcpy(TECHDATA::shield_hull_multiplier, multipliers,
               sizeof(multipliers));
        const uint16_t shield_classes[SHIELD_COUNT] = {0, 1, 3, 5, 7, 10};
        for (int i = 0; i < SHIELD_COUNT; ++i) {
            TECHDATA::shields[i].shield_class = shield_classes[i];
        }
        TECHDATA::multi_phased_shields_bonus = 50;
        TECHDATA::esd_bonus = 100;
        TECHDATA::hard_shields_damage_reduction = 3;
    }

    s_combat_data* Combat_Ship_(int16_t ship_idx) {
        return &combat_data[ship_idx];
    }

    s_current_design* Design_() {
        return &current_design;
    }

    void Set_Combat_Special_(int16_t special_id) {
        combat_data[0].special_device_flags[special_id / 8] |=
            (uint8_t)(1u << (special_id % 8));
    }

    void Set_Design_Special_(int16_t special_id) {
        for (int i = 0; i < 8; ++i) {
            if (current_design.special_devices[i] == 0) {
                current_design.special_devices[i] = special_id;
                return;
            }
        }
    }
}
