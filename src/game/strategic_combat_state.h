#pragma once

#include <cstdint>

#include "object_ids.h"

struct s_qship;

namespace game {
    struct s_strategic_combat_state {
        // Borrows the queue for the duration of quick combat or bombardment.
        s_qship* qcombat_data = nullptr;
        owner_slot attacking_faction{};
        owner_slot defending_faction{};
        id_colony cmbt_colony_id = NO_COLONY;
        int16_t combat_attacker_count = 0;
        int16_t combat_defender_count = 0;
        int16_t combat_total_ship_count = 0;
        int16_t combat_turn = 0;
        uint8_t colony_defense_flags = 0;
    };
}
