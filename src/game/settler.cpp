#include "pch.h"

namespace SETTLER {
    static void Count_Pop(
        s_colony* colony,
        int32_t race_idx,
        int32_t* pop_limits,
        int32_t* pop_counts) {
        if (pop_limits[race_idx] == 0) {
            pop_limits[race_idx] =
                COLCALC::Colony_Race_Pop_Limit(colony, (int16_t)race_idx);
        }
        pop_counts[race_idx]++;
    }

    int8_t __cdecl Add_Settler_To_Colony(value_type settler_data, s_colony* colony) {
        bool is_full = false;
        int16_t race_idx = (int16_t)Get_Race(settler_data);

        if (!Room_For_Another(colony, race_idx, 0)) {
            is_full = true;
        } else {
            if (Get_Prof(settler_data) == POP::PROF_FARMER) {
                int32_t farmer_count = 0;
                POP::value_type* target_pop = nullptr;

                for (int32_t i = 0; i < (uint8_t)colony->n_pops; ++i) {
                    POP::value_type pop_val = colony->pop[i];
                    if (POP::Is_Farmer(pop_val)) {
                        farmer_count++;
                        if (target_pop == nullptr && POP::Get_Race(pop_val) < POP::RACE_ANDROID) {
                            target_pop = &colony->pop[i];
                        }
                    }
                }

                if (farmer_count >= (uint8_t)colony->max_farms) {
                    if (race_idx < (int16_t)POP::RACE_ANDROID) {
                        Set_Prof(&settler_data, POP::PROF_SCIENTIST);
                    } else if (target_pop != nullptr) {
                        POP::Set_Prof(target_pop, POP::PROF_SCIENTIST);
                    }
                }
            }
        }

        if (!is_full) {
            uint8_t n_pops = (uint8_t)colony->n_pops;
            POP::value_type* pop_slot = &colony->pop[n_pops];
            POP::Set_Race(pop_slot, (uint32_t)race_idx);
            POP::Set_Original_Owner(pop_slot, (uint32_t)race_idx);
            POP::Set_Prof(pop_slot, Get_Prof(settler_data));
            POP::Set_Assigned(pop_slot, true);
            POP::Set_Conquered(pop_slot, false);
            colony->n_pops++;
        }

        return !is_full;
    }

    int32_t __cdecl N_Freighters_Player_Can_Scrap(int16_t player_idx) {
        return MOX::player[player_idx].n_freighters - (MOX::player[player_idx].settlers_freighted * 5);
    }

    bool __cdecl Room_For_Another(s_colony* colony, int16_t race_idx, int8_t include_freighters) {
        int32_t pop_limits[10] = {};
        int32_t pop_counts[10] = {};

        for (int32_t i = 0; i < (uint8_t)colony->n_pops; ++i) {
            Count_Pop(colony, (int32_t)POP::Get_Race(colony->pop[i]), pop_limits, pop_counts);
        }

        if (include_freighters != 0) {
            s_player* player = &MOX::player[(int)colony->owner];

            if (player->settlers_freighted > 0) {
                for (int32_t i = 0; i < (int32_t)player->settlers_freighted; ++i) {
                    value_type settler_data = player->settlers[i].val;
                    if (Get_Dest_Planet(settler_data) == colony->planet) {
                        Count_Pop(
                            colony,
                            (int32_t)Get_Race(settler_data),
                            pop_limits,
                            pop_counts);
                    }
                }
            }
        }

        if (pop_limits[race_idx] == 0) {
            pop_limits[race_idx] = COLCALC::Colony_Race_Pop_Limit(colony, race_idx);
        }

        int32_t total_pop_count = 0;
        for (int32_t counted_race = 0; counted_race < 10; ++counted_race) {
            total_pop_count += pop_counts[counted_race];
        }
        if (total_pop_count >= 42) {
            return false;
        }

        for (int32_t limiting_race = 0; limiting_race < 10; ++limiting_race) {
            if (pop_limits[limiting_race] < pop_limits[race_idx]) {
                continue;
            }

            int32_t constrained_pop_count = 0;
            for (int32_t counted_race = 0; counted_race < 10; ++counted_race) {
                if (pop_counts[counted_race] > 0 &&
                    pop_limits[counted_race] <= pop_limits[limiting_race]) {
                    constrained_pop_count += pop_counts[counted_race];
                }
            }

            if (pop_limits[limiting_race] <= constrained_pop_count) {
                return false;
            }
        }

        return true;
    }

    void __cdecl Move_Settlers() {
        s_player* curr_player = MOX::player;
        if (MOX::player + MOX::NUM_PLAYERS <= curr_player) {
            return;
        }

        do {
            bool has_arrivals = false;
            int32_t settler_idx = 0;
            int8_t arrivals_per_planet[MAX_PLANETS];
            int8_t over_limit_per_planet[MAX_PLANETS];
            const int32_t planet_count = (int32_t)(sizeof(arrivals_per_planet) / sizeof(arrivals_per_planet[0]));

            memset(arrivals_per_planet, 0, sizeof(arrivals_per_planet));
            memset(over_limit_per_planet, 0, sizeof(over_limit_per_planet));

            if (curr_player->settlers_freighted > 0) {
                do {
                    value_type val = curr_player->settlers[settler_idx].val;

                    uint32_t eta = (Get_Eta(val) - 1u) & 0x0fu;
                    Set_Eta(&val, eta);
                    Set_Source_Colony(&val, SOURCE_COLONY_IN_TRANSIT);
                    curr_player->settlers[settler_idx].val = val;

                    if (Get_Eta(val) == 0) {
                        int16_t dest_planet = Get_Dest_Planet(val);
                        has_arrivals = true;
                        arrivals_per_planet[dest_planet]++;

                        int32_t player_idx = (int32_t)(curr_player - MOX::player);
                        int16_t star_index = MOX::planet[dest_planet].star_index;
                        uint8_t blockaded = MOX::star[star_index].blockaded;

                        if ((((uint8_t)(blockaded >> ((uint8_t)player_idx & 0x1f))) & 1) == 0) {
                            if (EVENTS::Event_Check_Space_Anomaly_At_Star(star_index) == 0) {
                                int16_t colony_index = MOX::planet[dest_planet].colony_index;
                                if (colony_index != -1) {
                                    s_colony* colony = &MOX::colony[colony_index];
                                    if (colony->outpost_flag == 0) {
                                        if (colony->owner == player_idx) {
                                            if (Add_Settler_To_Colony(val, colony) == 0) {
                                                over_limit_per_planet[dest_planet]++;
                                            }
                                        }
                                    }
                                }
                            }
                        }

                        curr_player->settlers_freighted--;
                        int32_t remaining_settler_count = curr_player->settlers_freighted - settler_idx;
                        memmove(
                            &curr_player->settlers[settler_idx],
                            &curr_player->settlers[settler_idx + 1],
                            remaining_settler_count * sizeof(curr_player->settlers[0]));
                    } else {
                        settler_idx++;
                    }
                } while (settler_idx < curr_player->settlers_freighted);
            }

            if (has_arrivals) {
                for (int16_t planet_idx = 0; planet_idx < planet_count; ++planet_idx) {
                    if (arrivals_per_planet[planet_idx] != 0) {
                        s_MSG msg;
                        memset(&msg, 0, sizeof(msg));

                        msg.msg_type = MSG_TYPE_COLONY;
                        msg.u.colony.planet_idx = planet_idx;
                        msg.u.colony.subtype = MSG_COLONY_SUBTYPE_SETTLERS_ARRIVED;
                        msg.u.colony.c.settlers.settlers = arrivals_per_planet[planet_idx];
                        msg.u.colony.c.settlers.over_limit = over_limit_per_planet[planet_idx];

                        int32_t player_idx = (int32_t)(curr_player - MOX::player);
                        int16_t star_index = MOX::planet[planet_idx].star_index;
                        msg.u.colony.c.settlers.blockaded =
                            (uint8_t)(MOX::star[star_index].blockaded >> ((uint8_t)player_idx & 0x1f)) & 1;

                        MSG_::Add_Msg(msg, player_idx);
                    }
                }
            }

            curr_player++;
        } while (curr_player < MOX::player + MOX::NUM_PLAYERS);
    }

    void Add_Enroute_Msgs() {
        for (int16_t player_idx = 0; player_idx < MOX::NUM_PLAYERS; ++player_idx) {
            const s_player& player = MOX::player[player_idx];
            std::map<std::pair<int16_t, uint8_t>, uint16_t> counts;
            for (int i = 0; i < player.settlers_freighted && i < MAX_FREIGHTED_SETTLERS; ++i) {
                const value_type settler = player.settlers[i].val;
                const int16_t planet_idx = Get_Dest_Planet(settler);
                const uint8_t eta = static_cast<uint8_t>(Get_Eta(settler));
                if (eta != 0 && planet_idx >= 0 && planet_idx < MOX::planet_count) {
                    ++counts[{planet_idx, eta}];
                }
            }

            for (const auto& [destination, count] : counts) {
                const auto& [planet_idx, eta] = destination;
                s_MSG msg = {};
                msg.msg_type = MSG_TYPE_COLONY;
                msg.u.colony.planet_idx = planet_idx;
                msg.u.colony.subtype = MSG_COLONY_SUBTYPE_SETTLERS_ENROUTE;
                msg.u.colony.c.settlers_enroute = {count, eta};
                MSG_::Add_Msg(msg, player_idx);
            }
        }
    }

    int32_t __cdecl Settler_ETA(s_player* player, int16_t source_star, int16_t dest_star) {
        int32_t distance = GEO::Parsecs_Between_Stars(source_star, dest_star);
        if (distance == 0) {
            return 0;
        }

        int32_t speed = (uint8_t)player->ship_speed;
        if (speed < 2) {
            speed = 2;
        }

        distance = (distance + speed - 1) / speed;
        if (distance > 15) {
            distance = 15;
        }

        return distance;
    }

    void __cdecl Pop_Tries_To_Settle(
        s_colony* source_colony,
        int16_t selected_pop_idx,
        s_colony* dest_colony,
        s_settler_settle_result* result) {
        s_player* player = &MOX::player[source_colony->owner];
        const int16_t source_star_idx = MOX::planet[source_colony->planet].star_index;
        const int16_t dest_star_idx = MOX::planet[dest_colony->planet].star_index;

        memset(result, 0, sizeof(*result));

        if (dest_colony->owner != source_colony->owner) {
            result->dest_owner_mismatch = 1;
            return;
        }

        if ((((uint32_t)(uint8_t)MOX::star[source_star_idx].blockaded >>
                 ((uint32_t)(uint8_t)source_colony->owner & 0x1fU)) &
                1U) != 0) {
            result->source_blockaded = 1;
            return;
        }

        if (EVENTS::Event_Check_Space_Anomaly((int16_t)(source_colony - MOX::colony)) != 0) {
            result->source_space_anomaly = 1;
            return;
        }

        if (EVENTS::Event_Check_Plague((int16_t)(source_colony - MOX::colony)) != 0) {
            result->source_plague = 1;
            return;
        }

        if (dest_colony->outpost_flag != 0) {
            result->dest_is_outpost = 1;
            return;
        }

        if (!allow_last_population_transfer && source_colony->n_pops == 1) {
            result->only_one_pop_left = 1;
            return;
        }

        if (POP::Is_Conquered(source_colony->pop[selected_pop_idx])) {
            result->selected_pop_flag_0x400 = 1;
            return;
        }

        if (dest_colony == source_colony) {
            result->can_settle = 1;
            return;
        }

        if (dest_star_idx != source_star_idx) {
            if (player->n_freighters < player->settlers_freighted * 5 + 5) {
                result->insufficient_freighters = 1;
                return;
            }

            if ((uint16_t)player->settlers_freighted >= max_pop_freighted) {
                result->max_settlers_in_transit = 1;
                return;
            }
        }

        if (Room_For_Another(dest_colony, (int16_t)POP::Get_Race(source_colony->pop[selected_pop_idx]), 1) == 0) {
            result->no_room_at_destination = 1;
        }

        if ((((uint32_t)(uint8_t)MOX::star[dest_star_idx].blockaded >>
                 ((uint32_t)(uint8_t)dest_colony->owner & 0x1fU)) &
                1U) != 0) {
            result->dest_blockaded = 1;
        }

        if (EVENTS::Event_Check_Space_Anomaly((int16_t)(dest_colony - MOX::colony)) != 0) {
            result->dest_space_anomaly = 1;
        }

        result->eta_turns = (uint8_t)Settler_ETA(player, source_star_idx, dest_star_idx);
        result->can_settle = 1;
    }

    void __cdecl Settle_Pop(s_colony* source_colony, int16_t pop_index, s_colony* dest_colony) {
        if (dest_colony != source_colony) {
            s_player* owner_player = &MOX::player[(int32_t)source_colony->owner];
            const int16_t source_planet_index = source_colony->planet;
            const int16_t dest_planet_index = dest_colony->planet;
            const int16_t source_star_index = MOX::planet[source_planet_index].star_index;
            const int16_t dest_star_index = MOX::planet[dest_planet_index].star_index;
            POP::value_type* pop_slot = &source_colony->pop[(int32_t)pop_index];
            const POP::value_type pop_value = POP::Load(pop_slot);
            value_type encoded_settler = 0;

            Set_Race(&encoded_settler, POP::Get_Race(pop_value));
            Set_Prof(&encoded_settler, POP::Get_Prof(pop_value));

            if (dest_star_index == source_star_index) {
                Add_Settler_To_Colony(encoded_settler, dest_colony);
            } else {
                Set_Eta(
                    &encoded_settler,
                    (uint32_t)Settler_ETA(owner_player, source_star_index, dest_star_index));
                Set_Source_Colony(
                    &encoded_settler,
                    (int16_t)(source_colony - MOX::colony));
                Set_Dest_Planet(&encoded_settler, dest_colony->planet);

                const int32_t freighted_index = (int32_t)owner_player->settlers_freighted;
                owner_player->settlers[freighted_index].val = encoded_settler;
                owner_player->settlers_freighted =
                    (int16_t)(owner_player->settlers_freighted + 1);
            }

            const uint8_t last_pop_index =
                (uint8_t)((uint8_t)source_colony->n_pops - 1);
            const POP::value_type last_pop_value = source_colony->pop[last_pop_index];

            source_colony->n_pops = last_pop_index;
            POP::Store(pop_slot, last_pop_value);
        }
    }
} // namespace SETTLER