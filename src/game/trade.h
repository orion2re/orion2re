#pragma once
#include "object_ids.h"

struct s_player;
namespace game { struct s_game_state; }

namespace TRADE {
    /**
     * Starts a bilateral trade agreement between two players.
     * @param player Player starting the agreement.
     * @param other Player on the other side of the agreement.
     */
    void __cdecl Start_Trade_Agreement(s_player* player, game::id_player other);

    /**
     * Starts a bilateral research agreement between two players.
     * @param player Player starting the agreement.
     * @param other Player on the other side of the agreement.
     */
    void __cdecl Start_Research_Agreement(s_player* player, game::id_player other);

    /** Advances all active trade and research agreements, then refreshes population totals. */
    void __cdecl Process_Trade_And_Research_Agreements();
    void Process_Trade_And_Research_Agreements(game::s_game_state& world);
} // namespace TRADE