#pragma once

#include <array>
#include <cstdint>

#include "object_ids.h"
#include "orion2_consts.h"

namespace game {
    struct s_event_data {
        id_player player = NO_PLAYER;
        int8_t status = 0;
        int8_t turn_count = 0;
        int16_t target_id = -1;
        int16_t amount = -1;
        int16_t max_amount = -1;
        id_planet planet_target = NO_PLANET;
        id_colony colony_target = NO_COLONY;
        id_star star_target = NO_STAR;
        id_ship ship_target = NO_SHIP;

        bool operator==(const s_event_data&) const = default;
    };

    struct s_event_progression {
        std::array<s_event_data, EVENT_COUNT> records{};
        uint32_t last_event_stardate = 0;
        int16_t delay_count = 0;

        bool operator==(const s_event_progression&) const = default;
    };
}
