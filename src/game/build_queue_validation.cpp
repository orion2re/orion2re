#include "pch.h"

#include "build_queue.h"
#include "game_state.h"
#include "ship_ids.h"

namespace BUILD_QUEUE {
    static std::string Colony_Name(const game::s_game_state* world, const s_colony* colony) {
        std::string name = "Unknown player";
        if (colony->owner.id < world->player_count) {
            const s_player& player = world->players[colony->owner.id];
            name.assign(player.name, std::find(player.name, player.name + sizeof(player.name), '\0'));
            if (name.empty()) name = "Player " + std::to_string(colony->owner.id + 1);
        }
        const auto planet = world->planets.find(colony->planet_id);
        if (planet != world->planets.end()) {
            const auto star = world->stars.find(planet->second.star_id);
            if (star != world->stars.end() && planet->second.orbit >= 0 && planet->second.orbit < 5) {
                static const char* numerals[] = {"I", "II", "III", "IV", "V"};
                const auto& record = star->second;
                const std::string star_name(record.name, std::find(record.name, record.name + sizeof(record.name), '\0'));
                if (!star_name.empty()) return name + " - " + star_name + " " + numerals[planet->second.orbit];
            }
        }
        return name + " - colony " + std::to_string(colony->id.id + 1);
    }

    bool Validate_Queued_Ships(const game::s_game_state* world, std::string* diagnostic) {
        if (diagnostic != nullptr) diagnostic->clear();
        if (world == nullptr) return false;
        std::map<game::id_ship, game::id_colony> referenced;
        for (const auto& [colony_id, colony] : world->colonies) {
            if (colony.owner == game::NO_PLAYER) continue;
            for (const auto product : colony.producing) {
                if (!COLBLDG::Colony_Production_Is_Queued_Ship(product)) continue;
                const auto row = game::Legacy_Queued_Ship_Row(product);
                const auto key = row >= 0 ? game::Ship_Key_At_Slot(*world, row) : game::Queued_Ship_Key(product);
                const auto ship = world->ships.find(key);
                if (colony.owner.id >= world->player_count || ship == world->ships.end() ||
                    !game::Can_Complete_Queued_Hull(*world, colony, ship->second)) {
                    if (diagnostic != nullptr) {
                        *diagnostic = Colony_Name(world, &colony) +
                            ": a queued ship is missing, belongs to another player, or is no longer being built here.";
                    }
                    return false;
                }
                const auto [entry, inserted] = referenced.emplace(key, colony_id);
                if (!inserted) {
                    if (diagnostic != nullptr) {
                        *diagnostic = Colony_Name(world, &colony);
                        if (entry->second == colony_id) {
                            *diagnostic += ": the same ship appears more than once in the build queue.";
                        } else {
                            *diagnostic += " and " + Colony_Name(world, &world->colonies.at(entry->second)) +
                                " refer to the same ship build.";
                        }
                    }
                    return false;
                }
            }
        }
        return true;
    }
} // namespace BUILD_QUEUE
