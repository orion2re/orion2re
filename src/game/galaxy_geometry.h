#pragma once

#include <array>
#include <cstdint>

#include "consts.h"

struct s_nebula {
    int16_t x;
    int16_t y;
    int8_t type;

    bool operator==(const s_nebula&) const = default;
};

namespace game {
    struct s_galaxy_geometry {
        int16_t max_x = 0;
        int16_t max_y = 0;
        std::array<s_nebula, MAX_NEBULAS> nebulas{};
        uint8_t nebula_count = 0;

        bool operator==(const s_galaxy_geometry&) const = default;
    };
}
