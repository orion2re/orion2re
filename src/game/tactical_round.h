#pragma once

#include "combat_context.h"

namespace COMBINIT {
    // The action adapter owns unit actions and their effects. This driver owns
    // the checkpoints, including winner probes that the live adapter logs.
    template<class Actions>
    int16_t Run_Tactical_Round(game::s_combat_context& combat, Actions& actions) {
        auto first = combat.attacking_faction;
        auto second = combat.defending_faction;
        if (second.code == MAX_PLAYERS) {
            first = second;
            second = combat.attacking_faction;
        }

        actions.Refresh(false);
        actions.Service();
        actions.Reactivate(false);
        actions.Service();
        actions.Reset_Target();
        int16_t winner;

        if (!actions.Initiative()) {
            actions.Pass(first, false);
            actions.Winner();
            actions.Plasma(second, false);
            actions.Show();

            winner = actions.Winner();
            if (winner == 0) {
                actions.Reset_Target();
                actions.Pass(second, false);
                actions.Winner();
            }
            actions.Plasma(first, false);
            actions.Show();

            winner = actions.Winner();
            if (winner == 0) {
                actions.Reset_Target();
                actions.Pass(first, true);
                actions.Winner();
                actions.Black_Holes(first, true);
            }
            actions.Show();

            winner = actions.Winner();
            if (winner == 0) {
                actions.Reset_Target();
                actions.Pass(second, true);
                actions.Winner();
                actions.Black_Holes(second, true);
            }
            actions.Show();
            winner = actions.Winner();
        } else {
            constexpr game::owner_slot all_sides{0};
            actions.Pass(all_sides, false);
            actions.Black_Holes(all_sides, false);
            actions.Plasma(game::NO_OWNER, false);
            winner = actions.Winner();
            if (winner == 0) {
                actions.Maintenance(true);
                actions.Refresh(true);
                actions.Reactivate(true);
                actions.Service();
                actions.Pass(all_sides, true);
                actions.Black_Holes(all_sides, true);
                actions.Plasma(game::NO_OWNER, true);
                winner = actions.Winner();
            }
            actions.Show();
        }

        ++combat.combat_turn;
        actions.Finish_Round();
        return winner;
    }
}
