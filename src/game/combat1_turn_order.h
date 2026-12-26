#pragma once

#include "combat_context.h"

namespace COMBAT1 {
    inline auto& strict_wait_stage = game::current_combat.strict_wait_stage;
    extern int16_t side_wait_button;
    void Reset_Strict_Combat_Sequence(game::s_combat_context& combat);
}
