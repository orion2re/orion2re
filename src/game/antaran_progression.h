#pragma once

#include <cstdint>

#include "orion2_consts.h"
#include "player_bitmap.h"

namespace game {
    struct s_antaran_progression {
        int16_t attack_pressure = 0;
        int16_t resource_offensive = 0;
        int16_t resource_defensive = 0;
        int16_t defensive_ships[HULL_CLASS_COUNT]{};
        int16_t offensive_ships[HULL_CLASS_COUNT]{};
        int16_t offensive_deployed[HULL_CLASS_COUNT]{};
        uint8_t invasion_check_suppressed = 0; // Any nonzero value skips the turn's invasion check.
        int32_t invasion_stardate = 0;
        player_bitmap attack_notified_mask{};
        uint8_t offensive_titan_built = 0;
        uint8_t offensive_limit_exhausted_mask = 0;

        bool operator==(const s_antaran_progression&) const = default;
    };
}
