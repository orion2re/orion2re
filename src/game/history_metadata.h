#pragma once

#include <cstdint>

namespace game {
    inline constexpr int16_t HISTORY_SAMPLE_CAPACITY = 350;

    struct s_history_metadata {
        int16_t legacy_word = 2;
        int16_t next_sample = 0;
        int16_t population_scale = 0;
        int16_t production_scale = 0;
        int16_t fleet_scale = 0;
        int16_t technology_scale = 0;

        bool operator==(const s_history_metadata&) const = default;
    };
}
