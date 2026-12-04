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
    int16_t surrender_recipient_at_display;
    int16_t displayed_surrender_player;
    int surrender_count;
}

namespace MOX {
    s_player* player = players;
}

namespace DIP_SCRN {
    s_dipscrn_net_message net_diplomacy_message;
    int16_t net_diplomacy_esc_pressed;
    int16_t response_message;
    int16_t old_response_message;

    void __cdecl Get_Human_Surrender_Message(int16_t player_id) {
        displayed_surrender_player = player_id;
    }

    void __cdecl Diplomacy_Display_Response() {
        surrender_recipient_at_display = players[0].surrender_to;
    }
}

namespace COLCALC {
    bool __cdecl May_Surrender_Empire(int16_t player_id, int16_t target_id) {
        return players[player_id].surrender_to != target_id && players[target_id].surrender_to == -1;
    }

    void __cdecl Surrender_Empire(int16_t player_id, int16_t target_id) {
        ++surrender_count;
        players[player_id].surrender_to = static_cast<int8_t>(target_id);
    }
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

DOCTEST_TEST_CASE("the listener records a diplomatic surrender before showing the response") {
    players[0].surrender_to = -1;
    players[1].surrender_to = -1;
    surrender_count = 0;
    displayed_surrender_player = -1;
    surrender_recipient_at_display = -1;
    DIP_SCRN::response_message = DIP_NET_MSG_SURRENDER;
    DIP_SCRN::old_response_message = 1;

    DIP_SCRN::Handle_Net_Diplomacy_Surrender(0, 1);

    DOCTEST_CHECK(surrender_count == 1);
    DOCTEST_CHECK(surrender_recipient_at_display == 1);
    DOCTEST_CHECK(displayed_surrender_player == 0);
    DOCTEST_CHECK(DIP_SCRN::response_message == 0);
    DOCTEST_CHECK(DIP_SCRN::old_response_message == 0);
}

DOCTEST_TEST_CASE("the listener does not record a surrender a second time") {
    players[0].surrender_to = 1;
    players[1].surrender_to = -1;
    surrender_count = 0;

    DIP_SCRN::Handle_Net_Diplomacy_Surrender(0, 1);

    DOCTEST_CHECK(surrender_count == 0);
    DOCTEST_CHECK(players[0].surrender_to == 1);
}
