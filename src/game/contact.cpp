#include "pch.h"

namespace CONTACT {

    void Compute_Contacts(game::s_game_state& world) {
        uint8_t old_contacts[MAX_PLAYERS][MAX_PLAYERS];

        for (int i = 0; i < (int)world.player_count; ++i) {
            s_player* plr = &world.players[i];

            memcpy(old_contacts[i], plr->contact, sizeof(old_contacts[i]));
            memset(plr->contact, 0, sizeof(plr->contact));
            memset(plr->within_range, 0, sizeof(plr->within_range));

            plr->contact[i] = 1;
            plr->within_range[i] = 1;
            plr->just_established_contact.reset();
        }

        SHIPMOVE::s_fuel_range_queries fuel_range(world);
        auto colonies = game::Colonies_In_Slot_Order(world);
        for (auto& [roster_id, roster_colony] : colonies) {
            s_colony* colony_a = &roster_colony;
            if (colony_a->planet_id == game::NO_PLANET) {
                continue;
            }

            const auto player_a = colony_a->owner;
            if (player_a.id >= MAX_PLAYERS) continue;
            const auto owner_a = player_a.id;
            const auto& star_a = world.stars.at(world.planets.at(colony_a->planet_id).star_id);

            for (auto& [id, record] : colonies) {
                if (id == roster_id) break;
                auto* colony_b = &record;
                if (colony_b->planet_id == game::NO_PLANET) {
                    continue;
                }

                const auto player_b = colony_b->owner;
                if (player_b.id >= MAX_PLAYERS) continue;
                const auto owner_b = player_b.id;
                const auto& star_b = world.stars.at(world.planets.at(colony_b->planet_id).star_id);
                bool contact_made = false;

                // Check if player A can see colony B
                const auto reach_a = fuel_range.Reach(star_b, player_a);
                if (reach_a != SHIPMOVE::e_fuel_reach::outside) {
                    contact_made = true;
                    if (reach_a == SHIPMOVE::e_fuel_reach::normal) {
                        world.players[owner_a].within_range[owner_b] = 1;
                    }
                }

                // Check if player B can see colony A
                const auto reach_b = fuel_range.Reach(star_a, player_b);
                if (reach_b != SHIPMOVE::e_fuel_reach::outside) {
                    contact_made = true;
                    if (reach_b == SHIPMOVE::e_fuel_reach::normal) {
                        world.players[owner_b].within_range[owner_a] = 1;
                    }
                }

                if (contact_made) {
                    world.players[owner_a].contact[owner_b] = 1;
                    world.players[owner_b].contact[owner_a] = 1;
                }
            }
        }

        for (int i = 0; i < (int)world.player_count; ++i) {
            bool changed = false;
            s_player* plr = &world.players[i];

            for (int j = 0; j < (int)world.player_count; ++j) {
                if (old_contacts[i][j] != plr->contact[j]) {
                    changed = true;
                    if (old_contacts[i][j] == 0) {
                        plr->just_established_contact.set_slot(j);
                        plr->n_times_established_contact[j]++;
                    }
                    break;
                }
            }

            if (changed) {
                world.report_progress.something_interesting_happened[i] = 1;
            }
        }

        for (int i = 0; i < (int)world.player_count; ++i) {
            s_player* plr = &world.players[i];
            for (int j = 0; j < (int)world.player_count; ++j) {
                if (plr->contact[j] == 0) {
                    plr->trade_treaty[j] = 0;
                    plr->research_treaty[j] = 0;
                    const auto other = world.players[j].id;
                    spy::Bring_Home_Spies_Vs(world, plr->id, other);
                    spy::Bring_Home_Spies_Vs(world, other, plr->id);
                }
            }
        }
    }

} // namespace CONTACT
