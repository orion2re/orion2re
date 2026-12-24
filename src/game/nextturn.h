#pragma once
#include <cstdint>
#include "ship_ids.h"

namespace NEXTTURN {
    bool Validate_Turn_Inputs(const game::s_game_state& world);
    /** Advances the game to the next turn and handles any end-of-game transitions. */
    void __cdecl Next_Turn();
    /** Writes the periodic autosave slot when autosaving is enabled for the current game mode. */
    void __cdecl Do_Autosave();

    /** Processes end-of-turn simulation, AI, events, and state updates for the next turn. */
    bool Next_Turn_Calc();

    /** Returns the winning player ID, or NO_PLAYER when none is found. */
    game::id_player Get_Winner(const game::s_game_state& state);
} // namespace NEXTTURN
