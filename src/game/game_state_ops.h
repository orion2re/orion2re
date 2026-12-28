#pragma once

#include "game_state.h"
#include "entity_allocation.h"
#include "colony_slots.h"

namespace game {
    inline void Reset_Stars(s_game_state& state) {
        state.stars.clear();
        state.star_order.clear();
        state.star_order_sorted = true;
        state.next_star_id = 0;
        state.antares_destination = {};
    }

    inline std::optional<id_star> Create_Star(s_game_state& state, s_star_data star = {}) {
        if (state.stars.size() >= MAX_STARS || state.next_star_id == NO_STAR.id) return std::nullopt;
        star.id = id_star{state.next_star_id};
        const auto [it, added] = state.stars.try_emplace(star.id, star);
        if (!added) return std::nullopt;
        try {
            state.star_order.push_back(star.id);
        } catch (...) {
            state.stars.erase(it);
            throw;
        }
        ++state.next_star_id;
        return star.id;
    }

    inline std::optional<id_star> Replace_Draft_Star(s_game_state& state, size_t position) {
        if (position >= state.star_order.size() || state.next_star_id == NO_STAR.id) return std::nullopt;
        const id_star key{state.next_star_id};
        if (!state.stars.try_emplace(key, s_star_data{.id = key}).second) return std::nullopt;
        state.stars.erase(state.star_order[position]);
        state.star_order[position] = key;
        state.star_order_sorted = std::is_sorted(state.star_order.begin(), state.star_order.end());
        ++state.next_star_id;
        return key;
    }

    inline void Rebuild_Star_Order(s_game_state& state) {
        state.star_order.clear();
        state.star_order.reserve(state.stars.size());
        for (const auto& [key, star] : state.stars) state.star_order.push_back(key);
        state.star_order_sorted = true;
    }

    inline void Reset_Colonies(s_game_state& state) {
        state.colonies.clear();
        state.colony_slots.clear();
        state.next_colony_id = 0;
        Clear_Colony_Reservations(state);
        state.creation_budget.colonies.fill(0);
        state.creation_budget.colony_id_floor = 0;
    }

    inline std::optional<id_colony> Create_Colony(s_game_state& state, const s_colony& colony, bool reuse_first_hole = false) {
        uint64_t next = state.next_colony_id;
        if (state.creation_budget.enabled) {
            const auto peer = state.creation_budget.peer.id;
            if (state.player_count < 1 || state.player_count > MAX_PLAYERS ||
                peer >= state.player_count || colony.owner.id >= state.player_count || !state.creation_budget.colonies[colony.owner.id]) return std::nullopt;
            next += (peer + MAX_PLAYERS - next % MAX_PLAYERS) % MAX_PLAYERS;
        }
        if (next >= NO_COLONY.id) return std::nullopt;
        const id_colony key{static_cast<uint32_t>(next)};
        if (state.colonies.size() >= MAX_COLONIES || key == NO_COLONY) return std::nullopt;
        const auto [it, inserted] = state.colonies.try_emplace(key, colony);
        if (!inserted) return std::nullopt;
        it->second.id = key;
        Place_New_Colony_In_Slot(state, key, reuse_first_hole);
        state.next_colony_id = key.id + 1;
        if (state.creation_budget.enabled) --state.creation_budget.colonies[colony.owner.id];
        return key;
    }

    inline void Reset_Planets(s_game_state& state) {
        state.planets.clear();
        state.planet_order.clear();
        state.next_planet_id = 0;
    }

    inline std::optional<id_planet> Create_Planet(s_game_state& state, const s_planet_data& planet, bool reuse_first_hole = false) {
        const id_planet key{state.next_planet_id};
        if (state.planets.size() >= MAX_PLANETS || key == NO_PLANET) return std::nullopt;
        const auto [it, inserted] = state.planets.try_emplace(key, planet);
        if (!inserted) return std::nullopt;
        it->second.id = key;
        try {
            const auto hole = reuse_first_hole ? std::ranges::find(state.planet_order, NO_PLANET) : state.planet_order.end();
            if (hole != state.planet_order.end()) *hole = key;
            else state.planet_order.push_back(key);
        } catch (...) {
            state.planets.erase(it);
            throw;
        }
        ++state.next_planet_id;
        return key;
    }

    inline bool Erase_Planet(s_game_state& state, id_planet key, bool keep_draft_hole = false) {
        if (state.planets.erase(key) == 0) return false;
        if (keep_draft_hole) std::ranges::replace(state.planet_order, key, NO_PLANET);
        else std::erase(state.planet_order, key);
        return true;
    }
}
