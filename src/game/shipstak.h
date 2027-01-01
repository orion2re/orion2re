#pragma once
#include <cstdint>

namespace SHIPSTAK {
    enum class e_stealth_size_penalty : uint8_t {
        none,
        race,
        race_tech,
    };

    struct s_scan_bonus {
        uint16_t battle_scanner;
        uint16_t scout_lab;
        uint16_t star_base;
        uint8_t battlestation;
        uint8_t star_fortress;
        uint8_t no_scanner;
        uint8_t space_scanner;
        uint8_t tachyon_scanner;
        uint8_t neutron_scanner;
        uint8_t sensors;
        uint16_t planet;
        uint16_t fleet;
    };

    struct s_stealth_bonus {
        int16_t stealthy_ships;
        int16_t stealth_field;
        int16_t cloaking_device;
        int16_t phasing_cloak;
    };

    extern s_scan_bonus scan_bonus;
    extern s_stealth_bonus stealth_bonus;
    extern e_stealth_size_penalty stealth_size_penalty;

    inline bool Traveling_Size_Penalty_Applies(
        bool stealthy_race, bool has_device_bonus) {
        if (stealthy_race &&
            stealth_size_penalty != e_stealth_size_penalty::none) {
            return false;
        }
        if (has_device_bonus &&
            stealth_size_penalty == e_stealth_size_penalty::race_tech) {
            return false;
        }
        return true;
    }

    // Returns nonzero when the ship has the specified undamaged special device.
    // ship: Ship record to inspect.
    // special_idx: Special-device bit index to test.
    int16_t __cdecl Ship_Has_Special(const s_ship_data& ship, int16_t special_idx);

    // Returns true when the ship has any working stealth device.
    // ship: Ship record to inspect.
    bool __cdecl Ship_Has_Stealth_Device(const s_ship_data& ship);

    // Builds ship stacks from active ships and sorts each resulting stack.
    void Find_Ship_Stacks(const game::s_game_state& world);

    // Sorts a list of combat ship indexes in fleet-stack order.
    void Sort_Combat_Ship_List(const game::s_game_state& world, int16_t* ship_list, int16_t ship_count);
} // namespace SHIPSTAK