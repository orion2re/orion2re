#pragma once

#include "colony_slots.h"

namespace entity_allocation {
    inline size_t Ship_Count(const game::s_game_state& state) {
        return std::ranges::count_if(state.ships, [](const auto& entry) { return entry.second.status != 5; });
    }

    inline uint16_t* Ship_Allowance(game::s_multiplayer_creation_budget& creation, game::owner_slot owner) {
        if (owner.code < 0 || owner.code > 15) return nullptr;
        return owner.code < MAX_PLAYERS ? &creation.ships[owner.code] : &creation.nonplayer_ships;
    }

    inline bool Can_Create_Ship(const game::s_game_state& state, game::owner_slot owner) {
        if (!state.creation_budget.enabled) return true;
        if (state.player_count < 1 || state.player_count > MAX_PLAYERS ||
            (owner.code >= state.player_count && owner.code < MAX_PLAYERS)) return false;
        auto creation = state.creation_budget;
        const auto* credit = Ship_Allowance(creation, owner);
        return state.creation_budget.peer.id < state.player_count && credit && *credit && Ship_Count(state) < MAX_SHIPS;
    }

    inline void Retire_Ship(game::s_game_state& state, s_ship_data& ship) {
        if (state.creation_budget.enabled && ship.status != 5) {
            const auto entry = state.ships.find(ship.id);
            if (entry != state.ships.end() && &entry->second == &ship) {
                if (auto* credit = Ship_Allowance(state.creation_budget, ship.owner)) ++*credit;
            }
        }
        ship.status = 5;
    }

    inline bool Erase_Colony(game::s_game_state& state, game::id_colony key) {
        const auto entry = state.colonies.find(key);
        if (entry == state.colonies.end()) return false;
        if (state.creation_budget.enabled && entry->second.owner.id < MAX_PLAYERS) {
            ++state.creation_budget.colonies[entry->second.owner.id];
        }
        state.colonies.erase(entry);
        if (const auto slot = std::find(state.colony_slots.begin(), state.colony_slots.end(), key);
            slot != state.colony_slots.end()) *slot = game::NO_COLONY;
        return true;
    }

    inline bool Valid_Counts(const game::s_multiplayer_creation_budget& creation, size_t ship_count,
        size_t colony_count, uint32_t next_ship_id, uint32_t next_colony_id) {
        if (!creation.enabled) return creation == game::s_multiplayer_creation_budget{};
        size_t ships = ship_count + creation.nonplayer_ships;
        size_t colonies = colony_count;
        for (int player = 0; player < MAX_PLAYERS; ++player) {
            ships += creation.ships[player];
            colonies += creation.colonies[player];
        }
        return ships <= MAX_SHIPS && colonies <= MAX_COLONIES &&
            creation.ship_id_floor <= next_ship_id && creation.colony_id_floor <= next_colony_id;
    }

    inline bool Valid(const game::s_game_state& state, const game::s_multiplayer_creation_budget& creation) {
        return Valid_Counts(creation, Ship_Count(state), state.colonies.size(), state.next_ship_id, state.next_colony_id);
    }

    inline void Distribute(const game::s_game_state& state, size_t free,
        const std::array<size_t, MAX_PLAYERS>& demand, uint32_t stardate,
        std::array<uint16_t, MAX_PLAYERS>& credits, bool spare) {
        if (state.player_count < 1 || state.player_count > MAX_PLAYERS) return;
        int player = stardate % state.player_count;
        for (int skipped = 0; free && skipped < state.player_count;) {
            if (credits[player] < demand[player]) {
                ++credits[player];
                --free;
                skipped = 0;
            } else ++skipped;
            player = (player + 1) % state.player_count;
        }
        if (!spare) return;
        size_t participants = 0;
        for (int i = 0; i < state.player_count; ++i) participants += state.players[i].eliminated == 0;
        if (!participants) return;
        const auto share = free / participants;
        auto remainder = free % participants;
        for (int i = 0; i < state.player_count; ++i) {
            const auto p = (player + i) % state.player_count;
            if (state.players[p].eliminated != 0) continue;
            auto grant = share;
            if (remainder) {
                ++grant;
                --remainder;
            }
            credits[p] += static_cast<uint16_t>(grant);
        }
    }

    inline void Refresh_Ships(game::s_game_state& state, game::id_player peer,
        uint32_t stardate, int nonplayer_demand) {
        state.creation_budget.enabled = true;
        state.creation_budget.peer = peer;
        state.creation_budget.ship_id_floor = state.next_ship_id;
        state.creation_budget.ships.fill(0);
        size_t free = MAX_SHIPS - std::min<size_t>(MAX_SHIPS, Ship_Count(state));
        state.creation_budget.nonplayer_ships = static_cast<uint16_t>(std::min<size_t>(free, std::max(0, nonplayer_demand)));
        free -= state.creation_budget.nonplayer_ships;
        std::array<size_t, MAX_PLAYERS> demand{};
        for (const auto& [key, colony] : state.colonies) {
            if (colony.owner.id >= MAX_PLAYERS || colony.outpost_flag) continue;
            for (const auto product : colony.producing) {
                if (game::Queued_Ship_Key(product) == game::NO_SHIP && game::Legacy_Queued_Ship_Row(product) < 0) ++demand[colony.owner.id];
            }
        }
        if (peer.id < state.player_count) {
            const auto local = std::min(free, demand[peer.id]);
            state.creation_budget.ships[peer.id] = static_cast<uint16_t>(local);
            free -= local;
        }
        Distribute(state, free, demand, stardate, state.creation_budget.ships, true);
    }

    inline void Refresh_Colonies(game::s_game_state& state, game::id_player peer,
        uint32_t stardate, const std::array<size_t, MAX_PLAYERS>& demand) {
        state.creation_budget.enabled = true;
        state.creation_budget.peer = peer;
        state.creation_budget.colony_id_floor = state.next_colony_id;
        state.creation_budget.colonies.fill(0);
        game::Clear_Colony_Reservations(state);
        const auto free = MAX_COLONIES - std::min<size_t>(MAX_COLONIES, state.colonies.size());
        Distribute(state, free, demand, stardate, state.creation_budget.colonies, true);
    }
}
