#pragma once
#include <cstdint>
#include "ship_ids.h"
#include "combfind.h"

namespace SHIPS { struct s_nonplayer_placement; }
namespace newtech { struct s_research_context; }
namespace council { struct s_meeting_policy; }

namespace NEXTTURN {
    bool Validate_Turn_Inputs(const game::s_game_state& world);
    /** Advances the game to the next turn and handles any end-of-game transitions. */
    void __cdecl Next_Turn();
    /** Writes the periodic autosave slot when autosaving is enabled for the current game mode. */
    void __cdecl Do_Autosave();

    /** Processes end-of-turn simulation, AI, events, and state updates for the next turn. */
    bool Next_Turn_Calc();

    // Live profiling only: report completed phases and optionally stop before
    // encounters. A precombat sample must be discarded, not resumed as a turn.
    using t_phase_observer = void (*)(void*, const char*);
    bool Profile_Live_Turn(bool precombat_only, t_phase_observer observer, void* context);

    struct s_detached_turn_context {
        const SHIPS::s_nonplayer_placement& placement;
        const newtech::s_research_context& research;
        COMBFIND::t_resolve_encounter resolve_encounter = nullptr;
        game::id_player viewer = game::NO_PLAYER;
        uint8_t forced_event = 0;
        int16_t combat_x = 0;
        void (*council_checkpoint)(game::s_game_state&) = nullptr;
        const council::s_meeting_policy* council_policy = nullptr;
    };

    // Runs the native single-player turn without binding the live session or Lua.
    // Human-initiated encounters are skipped. Strategic mode has a native resolver;
    // other modes require a caller-supplied encounter resolver.
    bool Run_Detached_Turn(game::s_game_state& world, AIDATA::s_state& ai, const s_detached_turn_context& context);

    // Reconcile the world after events, before the live Council checkpoint.
    void Reconcile_After_Events(game::s_game_state& world, game::id_player local_player, int game_type);
    // Run recruitment and notices, record history, and advance the clock.
    void Finalize_Turn(game::s_game_state& world);

    /** Returns the winning player ID, or NO_PLAYER when none is found. */
    game::id_player Get_Winner(const game::s_game_state& state);
} // namespace NEXTTURN
