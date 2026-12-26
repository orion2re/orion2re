#include "pch.h"

#include <bitset>

namespace COLMOVE {
    game::id_colony cluster_colony_n = game::NO_COLONY;
    uint8_t g_hacky_dont_draw_cluster_flag;

    void __cdecl Clear_Cluster() {
        int16_t unemployed_idx = cluster_colony_n == game::NO_COLONY ? -1 : Get_First_Unemployed(cluster_colony_n);

        while (unemployed_idx != -1) {
            s_colony_pop* pop_flags = &game::current_state.colonies.at(cluster_colony_n).pop[unemployed_idx];

            if (!pop_flags->assigned) {
                pop_flags->assigned = true;
            }

            unemployed_idx = Get_First_Unemployed(cluster_colony_n);
        }

        cluster_colony_n = game::NO_COLONY;
        COLONY::Reset_Mouse_Picture();
    }

    void __cdecl Get_Cluster(game::id_colony colony_idx, int16_t start_pop_idx) {
        s_colony* colony = &game::current_state.colonies.at(colony_idx);

        if (POP::Is_Native(colony->pop[start_pop_idx]) && !native_population_transfer) {
            char* message = ESTRINGS::E_Strings(0x17e /* ESTR_NATIVES_CANNOT_BE_MOVED_TO_ANOTHER_JOB_OR_PLANET */);
            GENDRAW::Help(message);
            COLONY::Reset_Field_Mode();
            return;
        }

        cluster_colony_n = colony_idx;

        for (int16_t i = start_pop_idx; i < (int16_t)(uint8_t)colony->n_pops; ++i) {
            if (Pops_Identical(colony_idx, start_pop_idx, colony_idx, i)) {
                colony->pop[i].assigned = false;
            }
        }

        COLCALC::Colony_Calculation(colony_idx);
        COLONY::Clear_Mouse_Picture();
    }

    int16_t __cdecl Get_First_Unemployed(game::id_colony colony_idx) {
        s_colony& colony = game::current_state.colonies.at(colony_idx);
        uint8_t n_pops = (uint8_t)colony.n_pops;

        if (n_pops != 0) {
            for (int16_t i = 0; i < (int16_t)n_pops; ++i) {
                if (!colony.pop[i].assigned) {
                    return i;
                }
            }
        }

        return -1;
    }

    int16_t __cdecl Get_Num_Unemployed(game::id_colony colony_idx) {
        int16_t unemployed_count = 0;
        int16_t n_pops = (uint8_t)game::current_state.colonies.at(colony_idx).n_pops;

        for (int16_t i = 0; i < n_pops; ++i) {
            if (!game::current_state.colonies.at(colony_idx).pop[i].assigned) {
                unemployed_count++;
            }
        }

        return unemployed_count;
    }

    bool __cdecl Pops_Identical(game::id_colony source_colony_idx, int16_t source_pop_idx, game::id_colony dest_colony_idx, int16_t dest_pop_idx) {
        auto pop1 = game::current_state.colonies.at(source_colony_idx).pop[source_pop_idx];
        auto pop2 = game::current_state.colonies.at(dest_colony_idx).pop[dest_pop_idx];

        if (pop1.profession != pop2.profession) {
            return false;
        }

        int16_t state2 = COLONY::Pop_To_Pop_State(pop2);
        int16_t state1 = COLONY::Pop_To_Pop_State(pop1);

        if (state2 != state1) {
            return false;
        }

        if (pop1.group != pop2.group || pop1.conquered != pop2.conquered) {
            return false;
        }

        return true;
    }

    namespace {
        using e_stop = e_population_order_stop;

        e_stop Assign_Job(s_colony& colony, int16_t row, int16_t job, bool transfer) {
            auto& pop = colony.pop[row];
            if (POP::Is_Native(pop) && (job == ECON_RESEARCH || job == ECON_INDUSTRY)) return e_stop::native_job;
            if (pop.group == POP::RACE_ANDROID && pop.profession != job) return e_stop::android_job;
            const auto assigned = std::ranges::count_if(std::span(colony.pop).first(colony.n_pops),
                [job](const s_colony_pop& other) { return other.assigned && other.profession == job; });
            if (assigned >= MAX_COLONY_POPULATION || (!transfer && job == ECON_FOOD && assigned >= colony.max_farms)) {
                return e_stop::job_full;
            }
            pop.profession = static_cast<POP::e_prof>(job);
            pop.assigned = true;
            return e_stop::complete;
        }

        void Show_Job_Error(e_stop error) {
            switch (error) {
                case e_stop::native_locked:
                    GENDRAW::Help(ESTRINGS::E_Strings(0x17e)); break;
                case e_stop::native_job:
                    GENDRAW::Help(ESTRINGS::E_Strings(ESTR_THIS_COLONIST_IS_A_NATIVE_NATIVES_CAN_ONLY_FARM_OR_MINE)); break;
                case e_stop::android_job:
                    GENDRAW::Help(ESTRINGS::E_Strings(ESTR_THIS_COLONIST_IS_AN_ANDROID_AND_CANNOT_BE_RECONFIGURED_FOR_ANOTHER_JOB)); break;
                case e_stop::job_full:
                    GENDRAW::Help(ESTRINGS::E_Strings(ESTR_NO_ROOM_FOR_ANOTHER_COLONIST_IN_THIS_JOB_FIELD)); break;
                default: break;
            }
        }
    }

    s_population_order_result Apply_Population_Order(game::s_game_state& world,
        game::id_colony source, game::id_colony destination, std::span<const int16_t> rows,
        int16_t requested_job, s_settler_settle_result& last_transfer, t_confirm_transfer confirm, void* context) {
        last_transfer = {};
        auto from = world.colonies.find(source);
        auto to = world.colonies.find(destination);
        if (from == world.colonies.end() || to == world.colonies.end() ||
            from->second.n_pops > MAX_COLONY_POPULATION || to->second.n_pops > MAX_COLONY_POPULATION ||
            requested_job < -1 || requested_job > ECON_RESEARCH) return {.stop = e_stop::invalid};

        std::bitset<MAX_COLONY_POPULATION> pending;
        for (const auto row : rows) {
            if (row < 0 || row >= from->second.n_pops) return {.stop = e_stop::invalid};
            pending.set(row);
        }

        const bool transfer = source != destination;
        s_population_order_result result;
        for (int16_t row = 0; pending.any(); ) {
            if (!pending.test(row)) { ++row; continue; }
            auto& colony = from->second;
            if (!native_population_transfer && POP::Is_Native(colony.pop[row])) {
                result.stop = e_stop::native_locked;
                break;
            }
            if (transfer) {
                SETTLER::Pop_Tries_To_Settle(world, source, row, destination, &last_transfer);
                if (!last_transfer.can_settle) { result.stop = e_stop::transfer_blocked; break; }
                if (last_transfer.eta_turns || last_transfer.no_room_at_destination) {
                    if (!confirm) { result.stop = e_stop::declined; break; }
                    const auto source_before = colony;
                    const auto destination_before = to->second;
                    const auto date = world.stardate;
                    if (!confirm(last_transfer, result.processed, static_cast<int16_t>(pending.count()), context)) {
                        last_transfer.can_settle = 0;
                        result.stop = e_stop::declined;
                        break;
                    }
                    // The live confirmation can pump updates; discard the pre-prompt iterators.
                    from = world.colonies.find(source);
                    to = world.colonies.find(destination);
                    if (world.stardate != date || from == world.colonies.end() || to == world.colonies.end() ||
                        from->second != source_before || to->second != destination_before) {
                        result.stop = e_stop::changed;
                        break;
                    }
                    s_settler_settle_result refreshed{};
                    SETTLER::Pop_Tries_To_Settle(world, source, row, destination, &refreshed);
                    if (memcmp(&last_transfer, &refreshed, sizeof(refreshed)) != 0) {
                        result.stop = e_stop::changed;
                        break;
                    }
                }
            }

            auto& current = from->second;
            auto& pop = current.pop[row];
            const bool change_job = requested_job != -1 && requested_job != pop.profession;
            if (change_job) {
                result.stop = Assign_Job(current, row, requested_job, transfer);
                if (result.stop != e_stop::complete) break;
                result.job_changed = true;
                if (transfer) pop.assigned = false;
            }
            if (transfer) {
                // Settlement fills the vacated row with the last resident. Carry its selection with it.
                const auto tail = current.n_pops - 1;
                pending.set(row, pending.test(tail));
                pending.reset(tail);
                SETTLER::Settle_Pop(world, source, row, destination);
            } else {
                pop.assigned = true;
                pending.reset(row);
            }
            ++result.processed;
        }
        return result;
    }

    namespace {
        struct s_live_transfer_confirmation {
            int warning = 0;
        };

        bool Confirm_Transfer(const s_settler_settle_result& transfer, int16_t moved, int16_t remaining, void* context) {
            auto& last_warning = static_cast<s_live_transfer_confirmation*>(context)->warning;
            const int warning = transfer.eta_turns ? (transfer.no_room_at_destination ? 3 : 1) : 2;
            if (last_warning == warning) return true;
            last_warning = warning;

            char message[1000];
            if (warning == 1) {
                snprintf(message, sizeof(message), ESTRINGS::E_Strings(0x209), (uint32_t)transfer.eta_turns);
            } else if (warning == 3) {
                if (moved == 0) snprintf(message, sizeof(message), ESTRINGS::E_Strings(0x206), (uint32_t)transfer.eta_turns);
                else snprintf(message, sizeof(message), ESTRINGS::E_Strings(0x204), (int32_t)moved, (int32_t)remaining, (uint32_t)transfer.eta_turns);
            } else if (moved == 0) {
                strlcpy(message, ESTRINGS::E_Strings(0x205), sizeof(message));
            } else {
                snprintf(message, sizeof(message), ESTRINGS::E_Strings(0x203), (int32_t)moved, (int32_t)remaining);
            }

            COLONY::Reset_Mouse_Picture();
            const bool confirmed = GENDRAW::Do_Confirmation_Box(message) != 0;
            COLONY::full_draw = 1;
            COLONY::Clear_Mouse_Picture();
            return confirmed;
        }

        void Show_Transfer_Failure(const s_settler_settle_result& transfer, int16_t moved) {
            char message[1000];
            int16_t lines = 0;
            if (transfer.eta_turns) {
                ERIC::String_Builder2(message, sizeof(message), lines++,
                    ESTRINGS::E_Strings(transfer.no_room_at_destination ? 0xFC : 0xFE), (uint32_t)transfer.eta_turns);
            } else if (transfer.no_room_at_destination) {
                ERIC::String_Builder2(message, sizeof(message), lines++, ESTRINGS::E_Strings(0xFD));
            }
            const auto append = [&](bool flag, int16_t text) {
                if (flag) ERIC::String_Builder2(message, sizeof(message), lines++, ESTRINGS::E_Strings(text));
            };
            append(transfer.dest_is_outpost, 0x1FD);
            append(transfer.only_one_pop_left, 0x241);
            append(transfer.max_settlers_in_transit, 0x24D);
            append(transfer.source_blockaded, 0x207);
            append(transfer.insufficient_freighters, 0x184);
            append(transfer.dest_owner_mismatch, 0x211);
            append(transfer.field10_0xa, 0x20F);
            append(transfer.selected_pop_conquered, 0x20E);
            COLONY::Reset_Mouse_Picture();
            COLONY::full_draw = 1;
            if (lines) {
                if (moved) ERIC::String_Builder2(message, sizeof(message), lines, ESTRINGS::E_Strings(0x80), (int32_t)moved);
                TEXTBOX::Text_Box(ESTRINGS::E_Strings(0x1D6), message);
            } else {
                GENDRAW::Help(ESTRINGS::E_Strings(0xE4));
            }
            COLONY::Clear_Mouse_Picture();
        }

        void Show_Transfer_Success(const game::s_game_state& world, game::id_colony source, game::id_colony destination,
            const s_population_order_result& result, const s_settler_settle_result& transfer, const char* pop_string) {
            char source_name[20], destination_name[20], message[1000];
            strlcpy(source_name, HACCESS::Get_Planet_Name(world, world.colonies.at(source).planet_id), sizeof(source_name));
            strlcpy(destination_name, HACCESS::Get_Planet_Name(world, world.colonies.at(destination).planet_id), sizeof(destination_name));
            ERIC::String_Builder2(message, sizeof(message), 0, ESTRINGS::E_Strings(0x1D1),
                (int32_t)result.processed, pop_string, source_name, destination_name, (uint32_t)transfer.eta_turns);
            int16_t lines = 1;
            if (transfer.dest_blockaded) ERIC::String_Builder2(message, sizeof(message), lines++, ESTRINGS::E_Strings(0x84));
            if (transfer.field10_0xa) ERIC::String_Builder2(message, sizeof(message), lines++, ESTRINGS::E_Strings(0x85));
            if (result.job_changed || transfer.field10_0xa) ERIC::String_Builder2(message, sizeof(message), lines, ESTRINGS::E_Strings(0x83));
            COLONY::Reset_Mouse_Picture();
            TEXTBOX::Text_Box(ESTRINGS::E_Strings(0x1D5), message);
            COLONY::Clear_Mouse_Picture();
        }
    }

    void __cdecl Send_Cluster(game::id_colony colony_idx, int16_t requested_job) {
        auto& world = game::current_state;
        const auto source = cluster_colony_n;
        if (!world.colonies.contains(colony_idx)) {
            GENDRAW::Help(ESTRINGS::E_Strings(0x210));
            return;
        }
        const auto entry = world.colonies.find(source);
        if (entry == world.colonies.end()) return;
        const auto& colony = entry->second;
        if (colony.n_pops > MAX_COLONY_POPULATION) return;
        std::array<int16_t, MAX_COLONY_POPULATION> rows;
        size_t count = 0;
        for (int16_t i = 0; i < colony.n_pops; ++i) {
            if (!colony.pop[i].assigned) rows[count++] = i;
        }

        s_live_transfer_confirmation confirmation;
        s_settler_settle_result transfer{};
        char pop_string[52]{};
        if (count) Colony_Pop_String(source, rows.front(), pop_string, sizeof(pop_string));
        const auto result = Apply_Population_Order(world, source, colony_idx, std::span(rows).first(count),
            requested_job, transfer, Confirm_Transfer, &confirmation);
        switch (result.stop) {
            case e_stop::complete: break;
            case e_stop::transfer_blocked:
            case e_stop::declined: Show_Transfer_Failure(transfer, result.processed); break;
            case e_stop::changed:
                COLONY::full_draw = 1;
                return;
            default:
                Show_Job_Error(result.stop);
                return;
        }

        if (cluster_colony_n != source || !world.colonies.contains(source) || !world.colonies.contains(colony_idx)) return;
        COLONY::Col_Calc_Wrapper(source);
        if (colony_idx != source) {
            COLONY::Col_Calc_Wrapper(colony_idx);
            if (result.processed) {
                Show_Transfer_Success(world, source, colony_idx, result, transfer, pop_string);
                if (world.colonies.contains(source)) COLCALC::Colony_Calculation(source);
                if (world.colonies.contains(colony_idx)) COLCALC::Colony_Calculation(colony_idx);
            }
        }

        if (cluster_colony_n == source && world.colonies.contains(source) && Get_First_Unemployed(source) == -1) {
            COLONY::Reset_Mouse_Picture();
            COLONY::Reset_Field_Mode();
            cluster_colony_n = game::NO_COLONY;
        }
    }

    uint8_t __cdecl Give_Colonist_New_Job(game::id_colony colony_idx, int16_t pop_idx, int16_t new_job, bool inter_colony_transfer) {
        auto& colony = game::current_state.colonies.at(colony_idx);
        if (pop_idx < 0 || pop_idx >= colony.n_pops || colony.n_pops > MAX_COLONY_POPULATION ||
            new_job < ECON_FOOD || new_job > ECON_RESEARCH) return 0;
        const auto result = Assign_Job(colony, pop_idx, new_job, inter_colony_transfer);
        if (result == e_stop::complete) return 1;
        Show_Job_Error(result);
        return 0;
    }

    void __cdecl Colony_Pop_String(game::id_colony colony_idx, int16_t pop_idx, char* output_buffer, size_t output_buffer_size) {
        if (output_buffer_size == 0) {
            return;
        }

        auto pop_value = game::current_state.colonies.at(colony_idx).pop[pop_idx];

        if (MOX::settings.language == 4) {
            int16_t pop_state = COLONY::Pop_To_Pop_State(pop_value);
            char* pop_state_string = COLONY::Pop_State_String(pop_state);
            char* conquered_string = COLONY::Conquered_String(pop_value.conquered);
            char* pop_race_string = COLONY::Pop_Race_String(colony_idx, pop_idx);
            char* job_string = COLONY::Job_String(pop_value.profession);
            char* format = ESTRINGS::E_Strings(0x4C);

            snprintf(output_buffer, output_buffer_size, format, job_string, pop_race_string, conquered_string, pop_state_string);
            return;
        }

        char* job_string = COLONY::Job_String(pop_value.profession);
        int16_t pop_state = COLONY::Pop_To_Pop_State(pop_value);
        char* pop_state_string = COLONY::Pop_State_String(pop_state);
        char* pop_race_string = COLONY::Pop_Race_String(colony_idx, pop_idx);
        char* conquered_string = COLONY::Conquered_String(pop_value.conquered);
        char* format = ESTRINGS::E_Strings(0x4C);

        snprintf(output_buffer, output_buffer_size, format, conquered_string, pop_race_string, pop_state_string, job_string);
    }
} // namespace COLMOVE
