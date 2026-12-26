#pragma once

#include "game_state.h"

namespace council {
    // A decided vote is not a victory until the ruling is accepted.
    inline game::id_player Accepted_Winner(const game::s_game_state& state) {
        if (state.council.phase != game::e_council_phase::local_nominee_won &&
            state.council.phase != game::e_council_phase::other_nominee_won) return game::NO_PLAYER;
        if (state.player_count <= 0 || state.player_count > MAX_PLAYERS) return game::NO_PLAYER;

        auto winner = game::NO_PLAYER;
        for (int i = 0; i < state.player_count; ++i) {
            const auto& player = state.players[i];
            if (player.won_council_vote != 1) continue;
            if (winner != game::NO_PLAYER || player.id != game::id_player{static_cast<uint32_t>(i)}) return game::NO_PLAYER;
            winner = player.id;
        }
        return winner;
    }
}
