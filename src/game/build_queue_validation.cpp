#include "pch.h"

#include "build_queue.h"
#include "world_view.h"

namespace BUILD_QUEUE {
    static std::string Colony_Name(const game::s_view* world, int colony_idx) {
        const s_colony& colony = world->colonies[colony_idx];
        std::string name = "Unknown player";
        if (colony.owner >= 0 && colony.owner < world->Player_Count()) {
            const s_player& player = world->players[colony.owner];
            name.assign(player.name, std::find(player.name, player.name + sizeof(player.name), '\0'));
            if (name.empty()) name = "Player " + std::to_string(colony.owner + 1);
        }
        if (colony.planet >= 0 && colony.planet < world->Planet_Count()) {
            const s_planet_data& planet = world->planets[colony.planet];
            if (planet.star_index >= 0 && planet.star_index < world->Star_Count() &&
                planet.orbit >= 0 && planet.orbit < 5) {
                static const char* numerals[] = {"I", "II", "III", "IV", "V"};
                const s_star_data& star = world->stars[planet.star_index];
                const std::string star_name(star.name, std::find(star.name, star.name + sizeof(star.name), '\0'));
                if (!star_name.empty()) return name + " - " + star_name + " " + numerals[planet.orbit];
            }
        }
        return name + " - colony " + std::to_string(colony_idx + 1);
    }

    static bool Queued_Ship_Is_Valid(const game::s_view* world, const s_colony* colony, int16_t product) {
        if (!COLBLDG::Colony_Production_Is_Queued_Ship(product)) return false;
        const int ship_idx = COLBLDG::Colony_Production_Ship_Index(product);
        if (ship_idx < 0 || ship_idx >= world->Ship_Count() ||
            colony->planet < 0 || colony->planet >= world->Planet_Count()) {
            return false;
        }
        const s_ship_data& ship = world->ships[ship_idx];
        const int star_idx = world->planets[colony->planet].star_index;
        return colony->owner >= 0 && colony->owner < world->Player_Count() &&
            ship.owner == colony->owner && (ship.status == 4 || ship.status == 6) &&
            star_idx >= 0 && star_idx < world->Star_Count() && ship.location == star_idx;
    }

    bool Validate_Queued_Ships(const game::s_view* world, std::string* diagnostic) {
        if (diagnostic != nullptr) diagnostic->clear();
        std::vector<int> referenced(world->Ship_Count(), -1);
        for (int colony_idx = 0; colony_idx < world->Colony_Count(); ++colony_idx) {
            const s_colony& colony = world->colonies[colony_idx];
            if (colony.owner < 0) continue;
            for (int slot = 0; slot < 7; ++slot) {
                const int16_t product = colony.producing[slot];
                if (!COLBLDG::Colony_Production_Is_Queued_Ship(product)) continue;
                const int ship_idx = COLBLDG::Colony_Production_Ship_Index(product);
                if (!Queued_Ship_Is_Valid(world, &colony, product)) {
                    if (diagnostic != nullptr) {
                        *diagnostic = Colony_Name(world, colony_idx) +
                            ": a queued ship is missing, belongs to another player, or is no longer being built here.";
                    }
                    return false;
                }
                if (referenced[ship_idx] != -1) {
                    if (diagnostic != nullptr) {
                        *diagnostic = Colony_Name(world, colony_idx);
                        if (referenced[ship_idx] == colony_idx) {
                            *diagnostic += ": the same ship appears more than once in the build queue.";
                        } else {
                            *diagnostic += " and " + Colony_Name(world, referenced[ship_idx]) +
                                " refer to the same ship build.";
                        }
                    }
                    return false;
                }
                referenced[ship_idx] = colony_idx;
            }
        }
        return true;
    }
} // namespace BUILD_QUEUE
