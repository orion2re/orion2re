#include "pch.h"

namespace DIP_SCRN {
    void __cdecl Send_Diplomacy_Handshake(int16_t sender_player_id, int16_t target_player_id) {
        net_diplomacy_message.sender_player_id = static_cast<uint8_t>(sender_player_id);
        net_diplomacy_message.target_player_id = static_cast<uint8_t>(target_player_id);
        net_diplomacy_message.arg2 = -1;
        net_diplomacy_message.msg_type = DIP_NET_MSG_HANDSHAKE;

        NETMOX::Mox_Send_Message(
            MOX::player[sender_player_id].network_player_id,
            DIP_NET_PACKET_MESSAGE,
            &net_diplomacy_message,
            sizeof(net_diplomacy_message));
        RUSS::Mox_Update();
    }

    void __cdecl Send_Repulsive_Diplomacy_Goodbye(int16_t speaker_player_id, int16_t listener_player_id) {
        net_diplomacy_message.sender_player_id = static_cast<uint8_t>(speaker_player_id);
        net_diplomacy_message.target_player_id = static_cast<uint8_t>(listener_player_id);
        net_diplomacy_esc_pressed = 1;
        net_diplomacy_message.arg2 = -1;
        net_diplomacy_message.msg_type = 0x82;

        NETMOX::Mox_Send_Message(
            MOX::player[listener_player_id].network_player_id,
            DIP_NET_PACKET_MESSAGE,
            &net_diplomacy_message,
            sizeof(net_diplomacy_message));
        RUSS::Mox_Update();
    }

    void __cdecl Handle_Net_Diplomacy_Surrender(int16_t speaker_player_id, int16_t listener_player_id) {
        if (COLCALC::May_Surrender_Empire(speaker_player_id, listener_player_id)) {
            COLCALC::Surrender_Empire(speaker_player_id, listener_player_id);
        }
        response_message = 0;
        old_response_message = 0;
        Get_Human_Surrender_Message(speaker_player_id);
        Diplomacy_Display_Response();
    }
} // namespace DIP_SCRN
