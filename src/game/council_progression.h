#pragma once

#include <cstdint>

namespace game {
    enum class e_council_phase : int16_t {
        not_convened = 0,
        convened = 1,
        local_nominee_won = 2,
        other_nominee_won = 3,
    };

    struct s_council_progression {
        e_council_phase phase = e_council_phase::not_convened;
        int16_t next_meeting_turn = 0;

        bool operator==(const s_council_progression&) const = default;
    };
}
