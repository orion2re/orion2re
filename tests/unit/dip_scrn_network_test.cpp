#include "pch.h"

#include "doctest/doctest.h"

namespace {
    constexpr game::id_player speaker{0};
    constexpr game::id_player listener{1};
    s_dipscrn_net_message sent_message;
    int16_t sent_recipient;
    uint16_t sent_type;
    uint32_t sent_length;
    int send_count;
    int update_count;
    game::id_player surrender_recipient_at_display;
    game::id_player displayed_surrender_player;
    int surrender_count;
}

namespace DIP_SCRN {
    s_dipscrn_net_message net_diplomacy_message;
    int16_t net_diplomacy_esc_pressed;
    int16_t response_message;
    int16_t old_response_message;

    void Get_Human_Surrender_Message(const game::s_game_state&, game::id_player player_id) {
        displayed_surrender_player = player_id;
    }

    void Diplomacy_Display_Response(game::s_game& owner) {
        surrender_recipient_at_display = owner.world.players[0].surrender_to;
    }
}

namespace COLCALC {
    bool May_Surrender_Empire(const game::s_game_state& world, game::id_player player, game::id_player target) {
        const auto& players = world.players;
        return players[player.id].surrender_to != target && players[target.id].surrender_to == game::NO_PLAYER;
    }

    void Surrender_Empire(game::s_game_state& state, game::id_player player, game::id_player target) {
        ++surrender_count;
        state.players[player.id].surrender_to = target;
    }
}

namespace NETMOX {
    int32_t Mox_Send_Message(game::s_game&, int16_t recipient_net_id, uint16_t msg_type, void* packet, uint32_t packet_len) {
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
    void __cdecl Mox_Update(game::s_game&) {
        update_count++;
    }
}

DOCTEST_TEST_CASE("restricted diplomacy Good Bye sends the farewell to the listener") {
    game::s_game owner;
    auto& players = owner.world.players;
    constexpr int16_t listener_net_id = 29;
    players[0].network_player_id = 17;
    players[1].network_player_id = listener_net_id;
    DIP_SCRN::net_diplomacy_esc_pressed = 0;
    send_count = 0;
    update_count = 0;

    DIP_SCRN::Send_Repulsive_Diplomacy_Goodbye(owner, speaker, listener);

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
    game::s_game owner;
    auto& players = owner.world.players;
    players[0].surrender_to = game::NO_PLAYER;
    players[1].surrender_to = game::NO_PLAYER;
    surrender_count = 0;
    displayed_surrender_player = game::NO_PLAYER;
    surrender_recipient_at_display = game::NO_PLAYER;
    DIP_SCRN::response_message = DIP_NET_MSG_SURRENDER;
    DIP_SCRN::old_response_message = 1;

    DIP_SCRN::Handle_Net_Diplomacy_Surrender(owner, speaker, listener);

    DOCTEST_CHECK(surrender_count == 1);
    DOCTEST_CHECK(surrender_recipient_at_display == listener);
    DOCTEST_CHECK(displayed_surrender_player == speaker);
    DOCTEST_CHECK(DIP_SCRN::response_message == 0);
    DOCTEST_CHECK(DIP_SCRN::old_response_message == 0);
}

DOCTEST_TEST_CASE("the listener does not record a surrender a second time") {
    game::s_game owner;
    auto& players = owner.world.players;
    players[0].surrender_to = listener;
    players[1].surrender_to = game::NO_PLAYER;
    surrender_count = 0;

    DIP_SCRN::Handle_Net_Diplomacy_Surrender(owner, speaker, listener);

    DOCTEST_CHECK(surrender_count == 0);
    DOCTEST_CHECK(players[0].surrender_to == listener);
}
