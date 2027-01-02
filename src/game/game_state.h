#pragma once

#include <algorithm>
#include <array>
#include <map>
#include <memory>
#include <optional>
#include <vector>

#include "antaran_progression.h"
#include "colony_data.h"
#include "combat_context.h"
#include "combat_progress.h"
#include "consts.h"
#include "council_progression.h"
#include "event_progression.h"
#include "galaxy_geometry.h"
#include "game_rules.h"
#include "history_metadata.h"
#include "leader_data.h"
#include "message_data.h"
#include "object_ids.h"
#include "planet_data.h"
#include "player_data.h"
#include "report_data.h"
#include "ship_data.h"
#include "ship_stack_state.h"
#include "star_data.h"

namespace game {
    struct s_multiplayer_creation_budget {
        bool enabled = false;
        id_player peer = NO_PLAYER;
        uint32_t ship_id_floor = 0;
        uint32_t colony_id_floor = 0;
        std::array<uint16_t, MAX_PLAYERS> ships{};
        uint16_t nonplayer_ships = 0;
        std::array<uint16_t, MAX_PLAYERS> colonies{};

        bool operator==(const s_multiplayer_creation_budget&) const = default;
    };

    struct s_game_state {
        // Turn
        int32_t stardate = 0;
        uint32_t random_seed = 0;
        s_game_rules rules;

        // Players
        std::array<s_player, MAX_PLAYERS> players = player_roster::Make_Roster();
        int16_t player_count = 0;
        s_history_metadata history_metadata;

        // Planets
        std::map<id_planet, s_planet_data> planets;
        std::vector<id_planet> planet_order;
        uint32_t next_planet_id = 0;

        // Colonies
        std::map<id_colony, s_colony> colonies;
        std::vector<id_colony> colony_slots;
        uint32_t next_colony_id = 0;
        std::array<std::vector<id_colony>, MAX_PLAYERS> colony_reservations;
        std::map<id_colony, uint16_t> reserved_colony_slots;

        // Ships
        std::map<id_ship, s_ship_data> ships;
        std::vector<id_ship> ship_slots;
        std::array<owner_slot, MAX_SHIPS> spare_ship_owners{};
        uint32_t next_ship_id = 0;
        std::array<uint64_t, MAX_SHIPS> ship_generations{};
        mutable s_ship_stack_state ship_stacks;

        // Leaders
        std::array<s_leader_data, MAX_LEADERS> leaders{};

        // Stars
        std::map<id_star, s_star_data> stars;
        std::vector<id_star> star_order;
        bool star_order_sorted = true;
        uint32_t next_star_id = 0;

        // Galaxy geometry
        s_galaxy_geometry geometry;

        // Events
        s_event_progression events;

        // Antarans
        s_antaran_progression antarans;

        // Council
        s_council_progression council;

        // Reports
        std::array<s_report, MAX_REPORTS> reports{};
        int16_t report_count = 0;
        s_report_progress report_progress;

        // Messages
        s_message messages[MAX_MESSAGES]{};
        uint8_t first_message[MAX_PLAYERS]{};
        uint8_t message_count[MAX_PLAYERS]{};
        uint8_t message_capacity[MAX_PLAYERS]{};

        // Auxiliary
        s_star_data antares_destination{};
        s_multiplayer_creation_budget creation_budget;

        bool operator==(const s_game_state&) const = default;
    };

    inline int16_t s_ship_stack_state::Row(const s_game_state& world, int member) const {
        if (!Has_Member(member)) return -1;
        const auto [ship, row, end, selected] = members[member];
        if (ship == NO_SHIP) return -1;
        if (row >= 0 && static_cast<std::size_t>(row) < world.ship_slots.size() && world.ship_slots[row] == ship) return row;
        const auto found = std::ranges::find(world.ship_slots, ship);
        return found == world.ship_slots.end() ? -1 : static_cast<int16_t>(found - world.ship_slots.begin());
    }

    struct s_game_runtime;

    struct s_game {
        s_game_state world;
        std::unique_ptr<s_game_runtime, void (*)(s_game_runtime*)> runtime{nullptr, nullptr};
        s_combat_progress combat_progress;
        std::unique_ptr<s_combat_context> tactical_combat;

        s_combat_context& Combat() {
            if (!tactical_combat) tactical_combat = std::make_unique<s_combat_context>();
            return *tactical_combat;
        }
    };

} // namespace game
