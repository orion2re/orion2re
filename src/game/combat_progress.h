#pragma once

#include <cstdint>
#include <optional>

#include "object_ids.h"

namespace game {
    struct s_satellite_capture_state {
        id_colony colony_idx = NO_COLONY;
        int16_t building_idx = -1;
    };

    // Transient handoffs between turn, battle, and colony resolution.
    struct s_combat_progress {
        s_satellite_capture_state satellite_capture;
        std::optional<uint32_t> artemis_random_seed;
    };
}
