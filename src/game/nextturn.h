#pragma once
#include <cstdint>
#include "ship_ids.h"
#include "combfind.h"

namespace AIDATA { struct s_state; }
namespace game { struct s_game; }

namespace NEXTTURN {
    bool Validate_Turn_Inputs(const game::s_game_state& world, AIDATA::s_state& ai);
    /** Advances the game to the next turn and handles any end-of-game transitions. */
    void Next_Turn(game::s_game& owner, AIDATA::s_state& ai);
    /** Writes the periodic autosave slot when autosaving is enabled for the current game mode. */
    void Do_Autosave(const game::s_game& owner);

    /** Processes end-of-turn simulation, AI, events, and state updates for the next turn. */
    bool Next_Turn_Calc(game::s_game& owner, AIDATA::s_state& ai);

    // Reconcile the world after events, before the live Council checkpoint.
    void Reconcile_After_Events(game::s_game_state& world, game::id_player local_player, int game_type);
    // Run recruitment and notices, record history, and advance the clock.
    void Finalize_Turn(game::s_game_state& world);

    /** Returns the winning player ID, or NO_PLAYER when none is found. */
    game::id_player Get_Winner(const game::s_game_state& state);
} // namespace NEXTTURN
