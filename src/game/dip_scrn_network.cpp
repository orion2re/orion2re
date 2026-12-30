#include "pch.h"
#include "session_packet_serialization.h"

namespace DIP_SCRN {
    void Send_Diplomacy_Handshake(game::s_game& owner, game::id_player peer, game::id_player other) {
        net_diplomacy_message.sender_player_id = static_cast<uint8_t>(peer.id);
        net_diplomacy_message.target_player_id = static_cast<uint8_t>(other.id);
        net_diplomacy_message.arg2 = -1;
        net_diplomacy_message.msg_type = DIP_NET_MSG_HANDSHAKE;

        NETPROTO::Send_Diplomacy_Message(owner, owner.world.players.at(peer.id).network_player_id, net_diplomacy_message);
        RUSS::Mox_Update(owner);
    }

    void Send_Repulsive_Diplomacy_Goodbye(game::s_game& owner, game::id_player speaker, game::id_player listener) {
        net_diplomacy_message.sender_player_id = static_cast<uint8_t>(speaker.id);
        net_diplomacy_message.target_player_id = static_cast<uint8_t>(listener.id);
        net_diplomacy_esc_pressed = 1;
        net_diplomacy_message.arg2 = -1;
        net_diplomacy_message.msg_type = 0x82;

        NETPROTO::Send_Diplomacy_Message(owner, owner.world.players.at(listener.id).network_player_id, net_diplomacy_message);
        RUSS::Mox_Update(owner);
    }

    void Handle_Net_Diplomacy_Surrender(game::s_game& owner, game::id_player speaker, game::id_player listener) {
        if (COLCALC::May_Surrender_Empire(owner.world, speaker, listener)) {
            COLCALC::Surrender_Empire(owner.world, speaker, listener);
        }
        response_message = 0;
        old_response_message = 0;
        Get_Human_Surrender_Message(owner.world, speaker);
        Diplomacy_Display_Response(owner);
    }
} // namespace DIP_SCRN
