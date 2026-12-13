#include "pch.h"

namespace DIP_SCRN {
    void __cdecl Send_Diplomacy_Handshake(game::id_player peer, game::id_player other) {
        net_diplomacy_message.sender_player_id = static_cast<uint8_t>(peer.id);
        net_diplomacy_message.target_player_id = static_cast<uint8_t>(other.id);
        net_diplomacy_message.arg2 = -1;
        net_diplomacy_message.msg_type = DIP_NET_MSG_HANDSHAKE;

        NETMOX::Mox_Send_Message(
            game::current_state.players.at(peer.id).network_player_id,
            DIP_NET_PACKET_MESSAGE,
            &net_diplomacy_message,
            sizeof(net_diplomacy_message));
        RUSS::Mox_Update();
    }

    void __cdecl Send_Repulsive_Diplomacy_Goodbye(game::id_player speaker, game::id_player listener) {
        net_diplomacy_message.sender_player_id = static_cast<uint8_t>(speaker.id);
        net_diplomacy_message.target_player_id = static_cast<uint8_t>(listener.id);
        net_diplomacy_esc_pressed = 1;
        net_diplomacy_message.arg2 = -1;
        net_diplomacy_message.msg_type = 0x82;

        NETMOX::Mox_Send_Message(
            game::current_state.players.at(listener.id).network_player_id,
            DIP_NET_PACKET_MESSAGE,
            &net_diplomacy_message,
            sizeof(net_diplomacy_message));
        RUSS::Mox_Update();
    }

    void __cdecl Handle_Net_Diplomacy_Surrender(game::id_player speaker, game::id_player listener) {
        if (COLCALC::May_Surrender_Empire(speaker, listener)) {
            COLCALC::Surrender_Empire(game::current_state, speaker, listener);
        }
        response_message = 0;
        old_response_message = 0;
        Get_Human_Surrender_Message(speaker);
        Diplomacy_Display_Response();
    }
} // namespace DIP_SCRN
