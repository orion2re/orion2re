#include "pch.h"

#include "legacy_ids.h"
#include "msg_queue.h"
#include "ship_ids.h"

namespace maintain {
    static bool Ship_Is_At_Colony(const game::s_game_state& state, const s_ship_data& ship) {
        auto star_id = game::NO_STAR;
        const auto status = ship.status;
        const auto owner = factions::Legacy_Code(ship.owner);

        if (status == 0 || status == 4) {
            star_id = game::Star_Key_At_Row(state, game::Ship_Orbit_Row(state, ship.position, -1));
        } else if (status == 2) {
            star_id = game::Find_Star_At_Coordinates(state, ship.x, ship.y).value_or(game::NO_STAR);
        } else {
            return false;
        }

        const auto star = state.stars.find(star_id);
        return star != state.stars.end() && star->second.has_colony.test_slot(owner);
    }

    int16_t Ship_Scrap_Value(const game::s_game_state& state, const s_ship_data& ship) {
        if (Ship_Is_At_Colony(state, ship)) {
            return (int16_t)(ship.d.cost * ship_scrap_refund_percent / 100);
        }
        return 0;
    }

    /**
     * Iteratively scraps the cheapest ships matching criteria until player maintenance deficit is resolved.
     */
    void Kill_Ships(game::s_game_state& state, game::id_player player_id, bool at_colony_only, bool restricted_mission, int16_t ship_type,
        std::span<const int32_t, MAX_SHIPS> worths) {
        auto* player = &state.players.at(player_id.id);
        int16_t player_idx = (int16_t)(player->id.id);
        bool no_more_ships_found = false;

        while ((player->bc + player->surplus_bc < 0) && !no_more_ships_found) {
            s_ship_data* cheapest_ship = nullptr;
            int16_t min_worth = 0x7FFF;

            for (int16_t i = 0; i < static_cast<int16_t>(state.ship_slots.size()); ++i) {
                if (state.ship_slots[i] == ::game::NO_SHIP) continue;
                s_ship_data* ship = &ship_slots::At(state, i);

                if (factions::Legacy_Code(ship->owner) == player_idx &&
                    (int16_t)ship->d.ship_type == ship_type &&
                    ship->status < 3 /* Active */) {
                    if (at_colony_only && !Ship_Is_At_Colony(state, *ship)) {
                        continue;
                    }

                    if (restricted_mission) {
                        if (!(ship->mission == 0 || ship->mission == 3 || ship->mission == 7)) {
                            continue;
                        }
                    }

                    int16_t worth = worths[i];
                    if (worth < min_worth) {
                        min_worth = worth;
                        cheapest_ship = ship;
                    }
                }
            }

            if (cheapest_ship == nullptr) {
                no_more_ships_found = true;
            } else {
                int16_t scrap_cost = maintain::Ship_Scrap_Value(state, *cheapest_ship);
                player->bc += scrap_cost;

                if (player->objectives != PLAYER_OBJECTIVE_HUMAN) {
                    player->bc += state.rules.game_difficulty;
                }

                cheapest_ship->status = 7; /* Scrapped */

                COLCALC::Do_Player_Colony_Post_Production(state, player->id);

                const auto ship_index = ship_slots::Row_Of(state, *cheapest_ship);

                s_MSG msg;
                memset(&msg, 0, sizeof(msg));
                msg.msg_type = MSG_TYPE_SCRAP_SHIP;
                msg.u.scrap_ship.destination = {};
                if (cheapest_ship->position.kind == game::e_ship_location::at_star &&
                    cheapest_ship->position.target == game::e_ship_target::star)
                    msg.u.scrap_ship.destination = {game::e_star_destination::star, cheapest_ship->position.star_id};
                game::Set_Ship_Notice(msg.u.scrap_ship, ship_index, cheapest_ship->id);
                msg.u.scrap_ship.refund_bc = scrap_cost;

                MSG_QUEUE::Add(state, player->id, msg);

                if (cheapest_ship->officer_id != game::NO_LEADER) {
                    const auto officer = cheapest_ship->officer_id;
                    aileader::Reassign_Fleet_Officer(state, player->id, officer);

                    if (cheapest_ship->officer_id == officer) {
                        OFFICER::Move_Officer_To_Pool(state, officer);
                    }
                    cheapest_ship->officer_id = game::NO_LEADER;
                }

                if (&state == &game::current_state) MAINSCR::Update_Ship_Icons_In_Between_Turns();
            }
        }
    }
} // namespace maintain
