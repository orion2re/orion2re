#pragma once

#include "combat_context.h"

namespace CMBTMIS {

    void Clear_Fighter_Slot_History(game::s_combat_context& combat, int16_t missile_idx);
    void Reset_Fighter_Pursuit_History(game::s_combat_context& combat);
}
