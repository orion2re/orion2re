#pragma once

#include <set>
#include <vector>

#include "combat_fleets.h"
#include "ship_serialization.h"
#include "ship_slots.h"
#include "creation_serialization.h"

namespace combat_ship_sync {
    inline constexpr uint32_t HOST_ALLOCATION_MAX_BYTES = SERIAL::CREATION_ALLOWANCES_BYTES +
        2 * sizeof(uint32_t) + 2 * sizeof(uint16_t) + (MAX_SHIPS + MAX_COLONIES) * sizeof(uint32_t);

    struct s_host_allocation {
        uint32_t next_ship_id = 0;
        uint32_t next_colony_id = 0;
        std::set<game::id_ship> ships;
        std::set<game::id_colony> colonies;
        game::s_multiplayer_creation_budget creation_budget;
    };

    inline void Write_Host_Allocation(SERIAL::Writer_& writer, const game::s_game_state& state) {
        writer.Write_Uint32(state.next_ship_id);
        writer.Write_Uint32(state.next_colony_id);
        writer.Write_Uint16(static_cast<uint16_t>(entity_allocation::Ship_Count(state)));
        for (const auto& [key, ship] : state.ships) if (ship.status != 5) writer.Write_Uint32(key.id);
        writer.Write_Uint16(static_cast<uint16_t>(state.colonies.size()));
        for (const auto& [key, colony] : state.colonies) writer.Write_Uint32(key.id);
        SERIAL::Write_Creation_Allowances(writer, state.creation_budget);
    }

    inline bool Read_Host_Allocation(SERIAL::Reader_& reader, game::id_player peer, s_host_allocation& result) {
        s_host_allocation host;
        host.next_ship_id = reader.Read_Uint32();
        host.next_colony_id = reader.Read_Uint32();
        const auto ships = reader.Read_Uint16();
        if (ships > MAX_SHIPS || !reader.Require(ships * sizeof(uint32_t))) return false;
        for (uint16_t i = 0; i < ships; ++i) {
            const game::id_ship key{reader.Read_Uint32()};
            if (key.id >= host.next_ship_id || !host.ships.insert(key).second) return false;
        }
        const auto colonies = reader.Read_Uint16();
        if (colonies > MAX_COLONIES || !reader.Require(colonies * sizeof(uint32_t))) return false;
        for (uint16_t i = 0; i < colonies; ++i) {
            const game::id_colony key{reader.Read_Uint32()};
            if (key.id >= host.next_colony_id || !host.colonies.insert(key).second) return false;
        }
        if (!SERIAL::Read_Creation_Allowances(reader, peer, host.creation_budget) || !host.creation_budget.enabled ||
            !entity_allocation::Valid_Counts(host.creation_budget, ships, colonies, host.next_ship_id, host.next_colony_id)) return false;
        result = std::move(host);
        return true;
    }

    struct s_update {
        int16_t sender_row;
        int16_t local_row = -1;
        s_ship_data ship;
    };

    struct s_batch {
        std::vector<s_update> updates;
        std::vector<bool> updated_rows;
        int16_t extent = 0;
        uint32_t next_key = 0;
    };

    inline bool Read_Batch(SERIAL::Reader_& reader, const game::s_game_state& state, s_batch& result,
        std::optional<game::id_player> creator = {}, const std::set<game::id_ship>* host_live = nullptr,
        const std::set<game::id_ship>* replaceable = nullptr) {
        const int16_t sender_extent = reader.Read_Int16();
        if (reader.Failed() || sender_extent < 0 || sender_extent > MAX_SHIPS ||
            state.ship_slots.size() > MAX_SHIPS) return false;

        s_batch batch;
        batch.updated_rows.resize(MAX_SHIPS);
        batch.extent = static_cast<int16_t>(state.ship_slots.size());
        batch.next_key = state.next_ship_id;

        int16_t previous = -1;
        std::set<game::id_ship> received_keys;
        for (;;) {
            const auto sender_row = reader.Read_Int16();
            if (reader.Failed()) return false;
            if (sender_row == -1) break;
            if (sender_row <= previous || sender_row >= sender_extent) return false;
            previous = sender_row;

            s_update update{.sender_row = sender_row, .ship = {}};
            if (!SERIAL::Read_Ship_Packet(reader, update.ship, state) || update.ship.status == 5) return false;
            const auto key = update.ship.id;
            if (key == game::NO_SHIP || !received_keys.insert(key).second) return false;
            if (host_live && !host_live->contains(key)) return false;
            if (state.creation_budget.enabled && creator && !state.ships.contains(key) &&
                (creator->id >= state.player_count || key.id < state.creation_budget.ship_id_floor || key.id % MAX_PLAYERS != creator->id)) return false;
            batch.next_key = std::max(batch.next_key, key.id + 1);
            update.local_row = game::Ship_Row(state, key);
            if (update.local_row >= 0) {
                if (batch.updated_rows[update.local_row]) return false;
                batch.updated_rows[update.local_row] = true;
            }
            batch.updates.push_back(update);
        }

        const auto free_row = [&](int row) {
            return !batch.updated_rows[row] && (ship_slots::Available(state, row) ||
                (host_live && !host_live->contains(state.ship_slots[row])) ||
                (!host_live && replaceable && replaceable->contains(state.ship_slots[row]) && !received_keys.contains(state.ship_slots[row])));
        };
        int16_t candidate = 0;
        for (auto& update : batch.updates) {
            if (update.local_row < 0) {
                if (free_row(update.sender_row)) {
                    update.local_row = update.sender_row;
                } else {
                    while (candidate < MAX_SHIPS && !free_row(candidate)) ++candidate;
                    if (candidate == MAX_SHIPS) return false;
                    update.local_row = candidate++;
                }
                batch.updated_rows[update.local_row] = true;
            }
            batch.extent = std::max<int16_t>(batch.extent, update.local_row + 1);
        }
        result = std::move(batch);
        return true;
    }

    inline void Apply_Batch(game::s_game_state& state, const s_batch& batch) {
        auto creation = state.creation_budget;
        auto active = entity_allocation::Ship_Count(state);
        for (const auto& update : batch.updates) {
            if (!creation.enabled || !ship_slots::Available(state, update.local_row)) continue;
            if (active++ >= MAX_SHIPS) {
                throw std::logic_error("invalid remote ship allocation");
            }
            auto* credit = entity_allocation::Ship_Allowance(creation, update.ship.owner);
            if (!credit || !*credit) throw std::logic_error("ship allowance exhausted");
            --*credit;
        }
        const auto old_extent = static_cast<int16_t>(state.ship_slots.size());
        ship_slots::Grow(state, batch.extent);
        for (int row = old_extent; row < batch.extent; ++row) {
            if (!batch.updated_rows[row]) state.spare_ship_owners[row] = {};
        }
        state.creation_budget.enabled = false;
        for (const auto& update : batch.updates) ship_slots::Put(state, update.local_row, update.ship);
        state.creation_budget = creation;
        state.next_ship_id = batch.next_key;
    }

    inline void Apply_Host_Batch(game::s_game_state& state, const s_batch& batch, const s_host_allocation& host) {
        if (!entity_allocation::Valid_Counts(host.creation_budget, host.ships.size(), host.colonies.size(), host.next_ship_id, host.next_colony_id)) {
            throw std::logic_error("invalid host creation allowances");
        }
        for (const auto& update : batch.updates) {
            if (!host.ships.contains(update.ship.id)) throw std::logic_error("invalid host participant");
        }
        state.creation_budget.enabled = false;
        for (auto& [key, ship] : state.ships) {
            if (ship.status == 5 || host.ships.contains(key)) continue;
            ship.status = 5;
            ship.position.Set(game::NO_SHIP_LOCATION);
            ship.officer_id = game::NO_LEADER;
        }
        for (auto colony = state.colonies.begin(); colony != state.colonies.end();) {
            if (host.colonies.contains(colony->first)) { ++colony; continue; }
            const auto planet = state.planets.find(colony->second.planet_id);
            if (planet != state.planets.end() && planet->second.colony_id == colony->first) planet->second.colony_id = game::NO_COLONY;
            colony = state.colonies.erase(colony);
        }
        Apply_Batch(state, batch);
        state.next_ship_id = std::max(state.next_ship_id, host.next_ship_id);
        state.next_colony_id = std::max(state.next_colony_id, host.next_colony_id);
        state.creation_budget = host.creation_budget;
        for (auto& queue : state.colony_reservations) queue.clear();
    }

    inline game::s_combat_ship_order Participant_Order(const s_batch& batch, game::s_star_destination destination) {
        game::s_combat_ship_order order{.destination = destination};
        order.keys.reserve(batch.updates.size());
        for (const auto& update : batch.updates) {
            order.keys.push_back(update.ship.id);
            order.ranks.emplace(update.ship.id, update.sender_row);
        }
        return order;
    }

    inline std::vector<game::id_ship> Casualty_Keys(const game::s_game_state& state, const s_batch& batch,
        int combat_star_row, game::owner_slot attacker, game::owner_slot defender) {
        std::vector<game::id_ship> casualties;
        std::set<game::id_ship> surviving_keys;
        for (const auto& update : batch.updates) surviving_keys.insert(update.ship.id);
        for (int16_t row = 0; row < static_cast<int16_t>(state.ship_slots.size()); ++row) {
            if (state.ship_slots[row] == game::NO_SHIP) continue;
            const auto& ship = ship_slots::At(state, row);
            if (ship.id != game::NO_SHIP && !surviving_keys.contains(ship.id) &&
                (ship.owner == attacker || ship.owner == defender) &&
                ship.status != 5 && game::Ship_Orbit_Row(state, ship.position) == combat_star_row) {
                casualties.push_back(ship.id);
            }
        }
        return casualties;
    }
}
