#pragma once

#include <algorithm>
#include <cassert>
#include <ranges>
#include <set>

#include "game_state.h"

namespace game {
    // Keep the positional order independent of monotonic colony IDs. Worlds
    // assembled without slots (e.g. multiplayer updates) append by key.
    inline std::vector<id_colony> Colony_Slots(const s_game_state& state) {
        auto slots = state.colony_slots;
        size_t occupied = 0;
        for (auto& key : slots) {
            if (key == NO_COLONY) continue;
            if (!state.colonies.contains(key)) key = NO_COLONY;
            else ++occupied;
        }
        if (occupied == state.colonies.size()) return slots;
        std::set<id_colony> assigned;
        for (const auto key : slots) if (key != NO_COLONY) assigned.insert(key);
        for (const auto& [key, colony] : state.colonies) {
            if (assigned.contains(key)) continue;
            if (slots.size() < MAX_COLONIES) slots.push_back(key);
            else *std::find(slots.begin(), slots.end(), NO_COLONY) = key;
        }
        return slots;
    }

    inline std::vector<id_colony> Colony_Traversal_Slots(const s_game_state& state) {
        if (!state.creation_budget.enabled) return Colony_Slots(state);
        // Multiplayer peers can create records independently; local insertion
        // order must not become a shared turn input.
        std::vector<id_colony> keys;
        keys.reserve(state.colonies.size());
        for (const auto& [key, colony] : state.colonies) keys.push_back(key);
        return keys;
    }

    template<class State>
    auto Colonies_In_Slot_Order(State& state) {
        return Colony_Traversal_Slots(state) |
            std::views::filter([&state](id_colony key) { return state.colonies.contains(key); }) |
            std::views::transform([&state](id_colony key) -> auto& { return *state.colonies.find(key); });
    }

    inline void Place_New_Colony_In_Slot(s_game_state& state, id_colony key) {
        const auto entry = state.reserved_colony_slots.find(key);
        if (entry != state.reserved_colony_slots.end() &&
            (entry->second >= state.colony_slots.size() || !state.colonies.contains(state.colony_slots[entry->second]))) {
            const auto slot = entry->second;
            if (slot >= state.colony_slots.size()) state.colony_slots.resize(slot + 1, NO_COLONY);
            state.colony_slots[slot] = key;
            state.reserved_colony_slots.erase(entry);
            return;
        }
        if (entry != state.reserved_colony_slots.end()) state.reserved_colony_slots.erase(entry);
        if (state.colony_slots.empty() && state.colonies.size() > 1) {
            state.colony_slots = Colony_Slots(state);
        } else if (state.colony_slots.size() < MAX_COLONIES) {
            const auto slot = state.colony_slots.size();
            std::erase_if(state.reserved_colony_slots, [slot](const auto& entry) { return entry.second == slot; });
            state.colony_slots.push_back(key);
        } else {
            const auto vacant = std::find_if(state.colony_slots.begin(), state.colony_slots.end(),
                [&state](id_colony candidate) { return !state.colonies.contains(candidate); });
            assert(vacant != state.colony_slots.end());
            const auto slot = vacant - state.colony_slots.begin();
            std::erase_if(state.reserved_colony_slots, [slot](const auto& entry) { return entry.second == slot; });
            *vacant = key;
        }
    }

    inline void Clear_Colony_Reservations(s_game_state& state) {
        for (auto& queue : state.colony_reservations) queue.clear();
        state.reserved_colony_slots.clear();
    }
}
