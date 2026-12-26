#include "pch.h"

namespace MAPGEN {
    namespace {
        void Format_Star_Name(const char (*name_table)[15], const uint16_t* name_indices,
            int16_t star_idx, char* dest_name, size_t dest_size) {
            int32_t name_id = name_indices[star_idx % STAR_NAME_COUNT];
            int32_t numeral_id = star_idx / STAR_NAME_COUNT;
            const char* src_name = name_table[name_id];

            if (numeral_id == 0) {
                snprintf(dest_name, dest_size, "%.14s", src_name);
                return;
            }

            const char* numeral = MOX::roman_literals[numeral_id];
            int32_t base_name_length = (int32_t)dest_size -
                (int32_t)strlen(numeral) - 2;
            snprintf(dest_name, dest_size, "%.*s %s", base_name_length, src_name, numeral);
        }
    } // namespace

    /**
     * @brief Initializes and then shuffles an array of star name indices.
     *
     * This function fills the star name index array with every available name,
     * then performs one random swap per name to shuffle the order.
     */
    void __cdecl Randomize_Star_Names(uint16_t* star_name_indices) {
        Randomize_Star_Names(game::current_state, star_name_indices);
    }

    void Randomize_Star_Names(game::s_game_state& state, uint16_t* star_name_indices) {
        for (uint16_t i = 0; i < STAR_NAME_COUNT; ++i) {
            star_name_indices[i] = i;
        }

        for (int i = 0; i < STAR_NAME_COUNT; ++i) {
            int32_t idx1 = game_random::Random(state, STAR_NAME_COUNT) - 1;
            int32_t idx2 = game_random::Random(state, STAR_NAME_COUNT) - 1;

            if (idx1 != idx2) {
                uint16_t swapped_name_idx = star_name_indices[idx1];
                star_name_indices[idx1] = star_name_indices[idx2];
                star_name_indices[idx2] = swapped_name_idx;
            }
        }
    }

    void Prepare_Generated_Star_Names(s_map_generation& generation, const void* name_table, const uint16_t* name_indices) {
        generation.names_ready = false;
        for (int16_t i = 0; i < MAX_STARS; ++i) {
            Format_Star_Name(static_cast<const char (*)[15]>(name_table), name_indices, i,
                generation.names[i].data(), generation.names[i].size());
        }
        generation.names_ready = true;
    }

    bool Copy_Generated_Star_Name(int16_t star_idx, char* name, size_t name_size) {
        const auto* generation = s_map_generation_scope::Get();
        if (!generation || !generation->names_ready || star_idx < 0 ||
            star_idx >= MAX_STARS || name == nullptr || name_size == 0) {
            return false;
        }
        snprintf(name, name_size, "%s", generation->names[star_idx].data());
        return true;
    }
} // namespace MAPGEN
