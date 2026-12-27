#include "pch.h"

#include "game/netmox.h"

namespace NETMOX {
    s_diagnostic_network_ids Diagnostic_Network_Ids(const s_network& network) {
        return {network.net_host_id, network.local_net_id, network.host_election_winner_id};
    }

    int32_t Determine_Host_Player(const s_player* players, int32_t num_players, int16_t established_host_id, int32_t excluded_player) {
        if (players == nullptr || num_players <= 0) return -1;
        int32_t fallback = -1;
        for (int32_t i = 0; i < std::min<int32_t>(num_players, MAX_PLAYERS); ++i) {
            if (i == excluded_player || players[i].objectives != PLAYER_OBJECTIVE_HUMAN ||
                players[i].network_player_id == -1 || players[i].eliminated != 0) {
                continue;
            }
            if (players[i].network_player_id == established_host_id) return i;
            if (fallback == -1) fallback = i;
        }
        return fallback;
    }

    void Select_Gameplay_Host(s_network* network, const s_player* players, int32_t num_players) {
        const int player_idx = Determine_Host_Player(players, num_players, network->host_election_id);
        const int16_t host_id = player_idx == -1 ? -1 : players[player_idx].network_player_id;
        // Publish one authority before servicing packets; net_host_id is this peer's own identity.
        network->local_net_id = host_id;
        network->host_election_id = host_id;
        network->host_election_winner_id = host_id;
    }
} // namespace NETMOX
