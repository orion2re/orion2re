#include "pch.h"

namespace SYS {
    int __cdecl qsort_sys_disp(const void* a, const void* b) {
        const s_sys_disp* p1 = (const s_sys_disp*)a;
        const s_sys_disp* p2 = (const s_sys_disp*)b;
        return (int)p1->y - (int)p2->y;
    }

    void N_Ships_By_Type_In_Stack(const game::s_game_state& world, int16_t ship_node_idx,
        int16_t* total_count, int16_t* colony_ships_count, int16_t* outposts_count, int16_t* transports_count, int16_t* ship_sizes) {
        *total_count = 0;
        *colony_ships_count = 0;
        *outposts_count = 0;
        *transports_count = 0;
        memset(ship_sizes, 0, (SHIP_SIZE_DOOM_STAR + 1) * sizeof(int16_t));

        for (; ship_node_idx >= 0; ship_node_idx = world.ship_stacks.Next(ship_node_idx)) {
            const auto found = world.ships.find(world.ship_stacks.Ship(ship_node_idx));
            if (found == world.ships.end()) continue;
            const auto* ship = &found->second;

            int16_t size = (int16_t)ship->d.size;
            if (size > SHIP_SIZE_DOOM_STAR) {
                size = SHIP_SIZE_DOOM_STAR;
            }

            switch (ship->d.ship_type) {
                case SHIP_TYPE_COMBAT:
                    ship_sizes[size]++;
                    break;
                case SHIP_TYPE_COLONY:
                    (*colony_ships_count)++;
                    break;
                case SHIP_TYPE_TRANSPORT:
                    (*transports_count)++;
                    break;
                case SHIP_TYPE_OUTPOST:
                    (*outposts_count)++;
                    break;
                default:
                    break;
            }

            (*total_count)++;
        }
    }

    int16_t Print_Special_Building_Data(
        const s_colony& colony,
        int16_t x,
        int16_t* line_pos,
        int16_t* max_text_width,
        int16_t* total_height,
        int16_t line_spacing,
        bool draw) {
        int16_t visible_count = 0;
        const int16_t special_building_ids[7] = {
            BUILDING_STAR_FORTRESS,
            BUILDING_STAR_BASE,
            BUILDING_BATTLESTATION,
            BUILDING_MISSILE_BASE,
            BUILDING_GROUND_BATTERIES,
            BUILDING_STELLAR_CONVERTER,
            BUILDING_FIGHTER_GARRISON,
        };

        for (int16_t i = 0; i < 7; ++i) {
            const int16_t building_id = special_building_ids[i];

            if (colony.buildings[building_id] != 0) {
                if (visible_count == 0) {
                    *line_pos = static_cast<int16_t>(*line_pos + MISC::Get_Font_Style() + 3);
                    *total_height = static_cast<int16_t>(*total_height + MISC::Get_Font_Style() + 3);
                }

                *line_pos = static_cast<int16_t>(*line_pos + line_spacing);

                if (draw) {
                    fonts::Print(x, *line_pos, TECHDATA::buildings[building_id].name);
                } else {
                    *total_height = static_cast<int16_t>(*total_height + line_spacing);

                    const int16_t text_width =
                        fonts::Get_String_Width(TECHDATA::buildings[building_id].name);

                    if (*max_text_width < text_width) {
                        *max_text_width = text_width;
                    }
                }

                ++visible_count;
            }
        }

        return visible_count;
    }
} // namespace SYS
