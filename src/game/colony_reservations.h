#pragma once

#include <span>

#include "game_state.h"
#include "entity_allocation.h"
#include "colony_slots.h"

namespace game {
    // Fill unmet demand using the existing star priorities and reservations.
    inline void Fill_Colony_Reservations(s_game_state& state, int players, uint32_t stardate, size_t first_slot = 0) {
        if (players < 1 || players > MAX_PLAYERS || (!state.creation_budget.enabled && state.colonies.size() >= MAX_COLONIES)) return;

        std::array<size_t, MAX_PLAYERS> demand{};
        for (const auto& [id, star] : state.stars) {
            const auto colonizer = factions::Player(star.colonize_player);
            if (colonizer == game::NO_PLAYER || colonizer.id >= static_cast<uint32_t>(players)) continue;
            for (const auto& link : star.orbit_planet_ids) {
                const auto planet = state.planets.find(link);
                if (planet != state.planets.end() && planet->second.colony_id == NO_COLONY) ++demand[colonizer.id];
            }
        }

        if (state.creation_budget.enabled) {
            entity_allocation::Refresh_Colonies(state, state.creation_budget.peer, stardate, demand);
            return;
        }

        auto free = MAX_COLONIES - state.colonies.size();
        auto next = state.next_colony_id;
        auto slots = Colony_Slots(state);
        slots.resize(MAX_COLONIES, NO_COLONY);
        for (size_t player = 0; player < state.colony_reservations.size(); ++player) {
            const auto& queue = state.colony_reservations[player];
            free -= std::min(free, queue.size());
            demand[player] -= std::min(demand[player], queue.size());
            if (!queue.empty()) next = std::max(next, queue.back().id + 1);
        }
        for (const auto& [id, slot] : state.reserved_colony_slots) slots.at(slot) = id;
        size_t slot = first_slot;
        const auto first = stardate % players;
        while (free && next != NO_COLONY.id) {
            bool allocated = false;
            for (int i = 0; i < players && free && next != NO_COLONY.id; ++i) {
                const auto player = (first + i) % players;
                if (demand[player] == 0) continue;
                while (slot < slots.size() && slots[slot] != NO_COLONY) ++slot;
                if (slot == slots.size()) return;
                const id_colony id{next++};
                state.colony_reservations[player].push_back(id);
                state.reserved_colony_slots.emplace(id, static_cast<uint16_t>(slot++));
                --free;
                --demand[player];
                allocated = true;
            }
            if (!allocated) break;
        }
    }

    inline void Reserve_Colony_Ids(s_game_state& state, int players, uint32_t stardate) {
        Clear_Colony_Reservations(state);
        Fill_Colony_Reservations(state, players, stardate);
    }
}
