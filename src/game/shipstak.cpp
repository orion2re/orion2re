#include "pch.h"
#include <tuple>

namespace SHIPSTAK {

    int16_t __cdecl Ship_Has_Special(const s_ship_data& ship, int16_t special_idx) {
        int16_t has_special = 0;

        if (struct_::Read_Bit_Field(ship.d.special_device_flags, special_idx)) {
            if (!struct_::Read_Bit_Field(ship.special_device_damage_flags, special_idx)) {
                has_special = 1;
            }
        }

        return has_special;
    }

    bool __cdecl Ship_Has_Stealth_Device(const s_ship_data& ship) {
        if (Ship_Has_Special(ship, SPECIAL_STEALTH_FIELD) != 0) {
            return true;
        }

        if (Ship_Has_Special(ship, SPECIAL_CLOAKING_DEVICE) != 0) {
            return true;
        }

        if (Ship_Has_Special(ship, SPECIAL_PHASING_CLOAK) != 0) {
            return true;
        }

        return false;
    }

    static void Remove_Non_Detected_Ships(const game::s_game_state& world, std::vector<std::vector<int16_t>>& groups) {
        const int16_t player_num = legacy_world::Encode_Player_Slot(MOX::local_player);
        int32_t scan_range = scan_bonus.no_scanner;

        if ((int8_t)world.players[player_num].tech_applications[TECH_APP_SPACE_SCANNER] == TECH_RESEARCH_STATUS_RESEARCHED) {
            scan_range = scan_bonus.space_scanner;
        }
        if ((int8_t)world.players[player_num].tech_applications[TECH_APP_TACHYON_SCANNER] == TECH_RESEARCH_STATUS_RESEARCHED) {
            scan_range = scan_bonus.tachyon_scanner;
        }
        if ((int8_t)world.players[player_num].tech_applications[TECH_APP_NEUTRON_SCANNER] == TECH_RESEARCH_STATUS_RESEARCHED) {
            scan_range = scan_bonus.neutron_scanner;
        }
        if ((int8_t)world.players[player_num].tech_applications[TECH_APP_SENSORS] == TECH_RESEARCH_STATUS_RESEARCHED) {
            scan_range = scan_bonus.sensors;
        }

        for (auto& group : groups) {
            const s_ship_data& stack_head_ship = ship_slots::At(world, group.front());
            if ((int16_t)(int8_t)stack_head_ship.owner.code != player_num) {
                int32_t best_detection = -300;

                for (const auto& [roster_id, roster_colony] : world.colonies) {
                    const s_colony& colony = roster_colony;
                    if ((int16_t)(int8_t)legacy_world::Encode_Player_Slot(colony.owner) == player_num) {
                        const s_star_data& colony_star = world.stars.at(world.planets.at(colony.planet_id).star_id);

                        int32_t range_steps = (special::Range(
                                                   stack_head_ship.x,
                                                   stack_head_ship.y,
                                                   colony_star.x,
                                                   colony_star.y) +
                                                  29) /
                            30;

                        if (range_steps == 0) {
                            best_detection = scan_bonus.planet;
                        } else {
                            int32_t detection = scan_range;
                            if (colony.buildings[BUILDING_STAR_BASE] != 0) {
                                detection += scan_bonus.star_base;
                            }
                            if (colony.buildings[BUILDING_BATTLESTATION] != 0) {
                                detection += scan_bonus.battlestation;
                            }
                            if (colony.buildings[BUILDING_STAR_FORTRESS] != 0) {
                                detection += scan_bonus.star_fortress;
                            }
                            detection -= range_steps;
                            if (best_detection < detection) {
                                best_detection = detection;
                            }
                        }
                    }
                }

                for (int16_t other_ship_idx = 0; other_ship_idx < static_cast<int16_t>(world.ship_slots.size()); ++other_ship_idx) {
                    if (world.ship_slots[other_ship_idx] == game::NO_SHIP) continue;
                    const s_ship_data& other_ship = ship_slots::At(world, other_ship_idx);
                    if ((int16_t)(int8_t)other_ship.owner.code == player_num && (int8_t)other_ship.status < 3) {
                        int32_t range_steps = (special::Range(
                                                   stack_head_ship.x,
                                                   stack_head_ship.y,
                                                   other_ship.x,
                                                   other_ship.y) +
                                                  29) /
                            30;

                        if (range_steps == 0) {
                            best_detection = scan_bonus.fleet;
                        } else {
                            int32_t detection = scan_range - range_steps;
                            if (SHIPSTAK::Ship_Has_Special(other_ship, SPECIAL_BATTLE_SCANNER) != 0) {
                                detection += scan_bonus.battle_scanner;
                            }
                            if (SHIPSTAK::Ship_Has_Special(other_ship, SPECIAL_SCOUT_LAB) != 0) {
                                detection += scan_bonus.scout_lab;
                            }
                            if (best_detection < detection) {
                                best_detection = detection;
                            }
                        }
                    }
                }

                std::erase_if(group, [&](int16_t node_ship_idx) {
                    const s_ship_data& ship = ship_slots::At(world, node_ship_idx);
                    int16_t owner = (int16_t)(int8_t)ship.owner.code;

                    if (owner <= MAX_PLAYERS || ship.d.speed != 0) {
                        const bool stealthy_race =
                            owner < MAX_PLAYERS &&
                            world.players[owner].traits[TRAIT_STEALTHY_SHIPS] == 1;

                        int32_t device_bonus = 0;
                        if (SHIPSTAK::Ship_Has_Special(ship, SPECIAL_STEALTH_FIELD) != 0) {
                            device_bonus += stealth_bonus.stealth_field;
                        }
                        if (SHIPSTAK::Ship_Has_Special(ship, SPECIAL_CLOAKING_DEVICE) != 0) {
                            device_bonus += stealth_bonus.cloaking_device;
                        }
                        if (SHIPSTAK::Ship_Has_Special(ship, SPECIAL_PHASING_CLOAK) != 0) {
                            device_bonus += stealth_bonus.phasing_cloak;
                        }

                        int32_t detection = 0;
                        if (owner == MAX_PLAYERS) {
                            detection = -5;
                        } else if ((int8_t)ship.status == 1 &&
                            SHIPSTAK::Traveling_Size_Penalty_Applies(
                                stealthy_race, device_bonus != 0)) {
                            detection = -ship.d.size;
                        }

                        if (stealthy_race) {
                            detection += stealth_bonus.stealthy_ships;
                        }

                        detection += device_bonus;

                        return best_detection < detection;
                    }
                    return !HAROLD::Player_Has_Visited(world, MOX::local_player, game::Ship_Orbit_Row(world, ship.position));
                });
            }
        }
    }

    static int16_t Combat_Ship_Sort_Key(const s_ship_design* design) {
        return (int16_t)design->size * 50 + (int16_t)design->picture_num;
    }

    static int __cdecl Compare_Ships_By_Type(void* context, const void* left_entry, const void* right_entry);

    void Sort_Combat_Ship_List(const game::s_game_state& world, int16_t* ship_list, int16_t ship_count) {
        if (ship_count < 2) {
            return;
        }

        int16_t ship_entries[MAX_SHIPS * 2];
        for (int16_t i = 0; i < ship_count; ++i) {
            const int16_t ship_idx = ship_list[i];
            ship_entries[i * 2] = ship_idx;
            ship_entries[i * 2 + 1] = Combat_Ship_Sort_Key(&ship_slots::At(world, ship_idx).d);
        }

        const auto* context = &world;
        Legacy_Qsort(ship_entries, (size_t)ship_count, sizeof(ship_entries[0]) * 2, Compare_Ships_By_Type, &context);

        for (int16_t i = 0; i < ship_count; ++i) {
            ship_list[i] = ship_entries[i * 2];
        }
    }

    static int16_t Stack_Sort_Key(const s_ship_data& ship) {
        switch (ship.d.ship_type) {
            case SHIP_TYPE_COMBAT: return Combat_Ship_Sort_Key(&ship.d);
            case SHIP_TYPE_COLONY: return -1;
            case SHIP_TYPE_TRANSPORT: return -2;
            case SHIP_TYPE_OUTPOST: return -3;
            default: return -4;
        }
    }

    void Find_Ship_Stacks(const game::s_game_state& world) {
        using key = std::tuple<int, int16_t, int16_t, game::e_ship_location, game::e_ship_target, uint32_t>;
        std::map<key, std::size_t> group_by_position;
        std::vector<std::vector<int16_t>> groups;
        for (int16_t row = 0; row < std::ssize(world.ship_slots); ++row) {
            if (!ship_slots::Occupied(world, row)) continue;
            const auto& ship = ship_slots::At(world, row);
            if (ship.status >= 3) continue;
            const auto [entry, inserted] = group_by_position.try_emplace(
                key{ship.owner.code, ship.x, ship.y, ship.position.kind, ship.position.target, ship.position.star_id.id}, groups.size());
            if (inserted) groups.emplace_back();
            groups[entry->second].push_back(row);
        }
        if (world.players.at(MOX::local_player.id).traits[TRAIT_OMNISCIENCE] == 0) {
            Remove_Non_Detected_Ships(world, groups);
        }

        auto& view = world.ship_stacks;
        view.stacks.clear();
        view.members.clear();
        std::vector<std::array<int16_t, 2>> entries;
        const auto* context = &world;
        for (const auto& group : groups) {
            if (group.empty()) continue;
            const auto first = static_cast<int16_t>(view.members.size());
            const auto end = static_cast<int16_t>(view.members.size() + group.size());
            view.stacks.push_back({first, end});
            entries.clear();
            for (const auto row : group) entries.push_back({row, Stack_Sort_Key(ship_slots::At(world, row))});
            if (entries.size() > 1) Legacy_Qsort(entries.data(), entries.size(), sizeof(entries.front()), Compare_Ships_By_Type, &context);
            for (const auto& entry : entries) view.members.push_back({world.ship_slots[entry[0]], entry[0], end});
        }
    }

    static int __cdecl Compare_Ships_By_Type(void* context, const void* left_entry, const void* right_entry) {
        const auto& world = **static_cast<const game::s_game_state**>(context);
        const int16_t* left_words = (const int16_t*)left_entry;
        const int16_t* right_words = (const int16_t*)right_entry;

        const int type_order = (int)right_words[1] - (int)left_words[1];
        if (type_order != 0) {
            return type_order;
        }

        const auto& left_ship = ship_slots::At(world, left_words[0]);
        const auto& right_ship = ship_slots::At(world, right_words[0]);
        const bool left_is_combat = left_ship.d.ship_type == SHIP_TYPE_COMBAT;
        const bool right_is_combat = right_ship.d.ship_type == SHIP_TYPE_COMBAT;
        if (!left_is_combat || !right_is_combat) {
            return (int)right_is_combat - (int)left_is_combat;
        }

        // Separate different hulls if their packed size/picture keys coincide.
        const int size_order = (int)right_ship.d.size - (int)left_ship.d.size;
        if (size_order != 0) {
            return size_order;
        }

        return (int)right_ship.crew_experience - (int)left_ship.crew_experience;
    }

} // namespace SHIPSTAK
