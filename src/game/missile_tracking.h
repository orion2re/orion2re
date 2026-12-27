#pragma once

#include "combat_context.h"

namespace CMBTMIS {
    inline auto& incoming_x = game::current_combat.incoming_x;
    inline auto& incoming_y = game::current_combat.incoming_y;
    inline auto& incoming_valid = game::current_combat.incoming_valid;

    void Clear_Fighter_Slot_History(int16_t missile_idx);
    void Clear_Fighter_Slot_History(game::s_combat_context& combat, int16_t missile_idx);
    void Reset_Fighter_Pursuit_History(game::s_combat_context& combat);
}
