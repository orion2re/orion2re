#include "pch.h"
#include "session_packet_serialization.h"

namespace COMBAT1 {
    int32_t Send_Tactical_Combat_Message(game::s_game& owner, game::id_player player, int16_t message_code, int16_t arg1, int16_t arg2, int16_t arg3) {
        if (player.id >= MAX_PLAYERS) return 0;
        s_net_tactical_combat_message combat_msg;

        combat_msg.viewport_x = MOX::cur_combat_x;
        combat_msg.viewport_y = MOX::cur_combat_y;
        combat_msg.random_seed = owner.world.random_seed;
        combat_msg.message_code = message_code;
        combat_msg.arg1 = arg1;
        combat_msg.arg2 = arg2;
        combat_msg.arg3 = arg3;

        int16_t net_id = owner.world.players[player.id].network_player_id;

        NETMOX::Net_Debug_Log(
            "tactical action send local_player=%d target_player=%d target_net_id=%d action=%d args=%d,%d,%d turn=%d cur_ship=%d cur_ptr=%d",
            (int)legacy_world::Encode_Player_Slot(MOX::local_player),
            (int)player.id,
            (int)net_id,
            (int)message_code,
            arg1,
            arg2,
            arg3,
            (int)owner.Combat().combat_turn,
            owner.Combat().cur_ship,
            (int)MOX::cur_ptr);
        auto bytes = NETPROTO::Encode_Tactical_Action(combat_msg);
        return NETMOX::Mox_Send_Message(owner, net_id, TACTICAL_NET_PACKET_ACTION, bytes.data(), bytes.size());
    }

    int32_t Send_Combat_Side_Wait_Message(game::s_game& owner, game::id_player player) {
        return Send_Tactical_Combat_Message(
            owner, player, TACTICAL_NET_MSG_SIDE_WAIT, 0, 0, 0);
    }
} // namespace COMBAT1
