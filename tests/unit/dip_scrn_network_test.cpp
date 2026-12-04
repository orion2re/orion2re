#include "pch.h"

#include "doctest/doctest.h"

namespace {
    s_player players[2];
    s_dipscrn_net_message sent_message;
    int16_t sent_recipient;
    uint16_t sent_type;
    uint32_t sent_length;
    int send_count;
    int update_count;
}

namespace MOX {
    s_player* player = players;
}

namespace DIP_SCRN {
    s_dipscrn_net_message net_diplomacy_message;
    int16_t net_diplomacy_esc_pressed;
}

namespace NETMOX {
    int32_t __cdecl Mox_Send_Message(int16_t recipient_net_id, uint16_t msg_type, void* packet, uint32_t packet_len) {
        send_count++;
        sent_recipient = recipient_net_id;
        sent_type = msg_type;
        sent_length = packet_len;
        if (packet_len == sizeof(sent_message)) {
            memcpy(&sent_message, packet, sizeof(sent_message));
        }
        return 1;
    }
}

namespace RUSS {
    void __cdecl Mox_Update() {
        update_count++;
    }
}

DOCTEST_TEST_CASE("restricted diplomacy Good Bye sends the farewell to the listener") {
    constexpr int16_t listener_net_id = 29;
    players[0].network_player_id = 17;
    players[1].network_player_id = listener_net_id;
    DIP_SCRN::net_diplomacy_esc_pressed = 0;
    send_count = 0;
    update_count = 0;

    DIP_SCRN::Send_Repulsive_Diplomacy_Goodbye(0, 1);

    DOCTEST_REQUIRE(send_count == 1);
    DOCTEST_CHECK(sent_recipient == listener_net_id);
    DOCTEST_CHECK(sent_type == DIP_NET_PACKET_MESSAGE);
    DOCTEST_REQUIRE(sent_length == sizeof(s_dipscrn_net_message));
    DOCTEST_CHECK(sent_message.sender_player_id == 0);
    DOCTEST_CHECK(sent_message.target_player_id == 1);
    DOCTEST_CHECK(static_cast<int16_t>(sent_message.msg_type) == 0x82);
    DOCTEST_CHECK(static_cast<int16_t>(sent_message.arg2) == -1);
    DOCTEST_CHECK(DIP_SCRN::net_diplomacy_esc_pressed == 1);
    DOCTEST_CHECK(update_count == 1);
}
