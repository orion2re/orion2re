#pragma once

#include <array>
#include <type_traits>

#include "netstart.h"
#include "serialization.h"

namespace NETPROTO {
    inline constexpr uint32_t ELECTION_RANK_BYTES = 5;
    inline constexpr uint32_t NETWORK_SYNC_STATUS_BYTES = 4;
    inline constexpr uint32_t DIPLOMACY_MESSAGE_BYTES = 8;
    inline constexpr uint32_t TACTICAL_ACTION_BYTES = 16;
    inline constexpr uint32_t SETUP_PREFIX_BYTES = 96;
    inline constexpr uint32_t POSITION_RESULT_BYTES = 4;

    inline auto Encode_Position_Result(int32_t slot) {
        std::array<uint8_t, POSITION_RESULT_BYTES> bytes;
        SERIAL::Writer_ writer(bytes.data(), bytes.size(), "position result overflow");
        writer.Write_Int32(slot);
        return bytes;
    }

    inline auto Encode_Election_Rank(int32_t rank, int8_t hit_next) {
        std::array<uint8_t, ELECTION_RANK_BYTES> bytes;
        SERIAL::Writer_ writer(bytes.data(), bytes.size(), "election rank overflow");
        writer.Write_Int32(rank);
        writer.Write_Int8(hit_next);
        return bytes;
    }

    inline auto Encode_Diplomacy_Message(const s_dipscrn_net_message& message) {
        std::array<uint8_t, DIPLOMACY_MESSAGE_BYTES> bytes;
        SERIAL::Writer_ writer(bytes.data(), bytes.size(), "diplomacy message overflow");
        writer.Write_Uint8(message.sender_player_id);
        writer.Write_Uint8(message.target_player_id);
        writer.Write_Int16(message.arg1);
        writer.Write_Int16(message.msg_type);
        writer.Write_Int16(message.arg2);
        return bytes;
    }

    inline s_dipscrn_net_message Read_Diplomacy_Message(SERIAL::Reader_& reader) {
        return {reader.Read_Uint8(), reader.Read_Uint8(), reader.Read_Int16(), reader.Read_Int16(), reader.Read_Int16()};
    }

    inline void Send_Diplomacy_Message(game::s_game& owner, int16_t recipient, const s_dipscrn_net_message& message) {
        auto bytes = Encode_Diplomacy_Message(message);
        NETMOX::Mox_Send_Message(owner, recipient, DIP_NET_PACKET_MESSAGE, bytes.data(), bytes.size());
    }

    inline auto Encode_Tactical_Action(const s_net_tactical_combat_message& message) {
        std::array<uint8_t, TACTICAL_ACTION_BYTES> bytes;
        SERIAL::Writer_ writer(bytes.data(), bytes.size(), "tactical action overflow");
        writer.Write_Int16(message.viewport_x);
        writer.Write_Int16(message.viewport_y);
        writer.Write_Int32(message.random_seed);
        writer.Write_Int16(message.message_code);
        writer.Write_Int16(message.arg1);
        writer.Write_Int16(message.arg2);
        writer.Write_Int16(message.arg3);
        return bytes;
    }

    inline s_net_tactical_combat_message Read_Tactical_Action(SERIAL::Reader_& reader) {
        return {reader.Read_Int16(), reader.Read_Int16(), reader.Read_Int32(), reader.Read_Int16(),
            reader.Read_Int16(), reader.Read_Int16(), reader.Read_Int16()};
    }

    template<class Packet>
    auto Encode_Setup_Prefix(const Packet& packet) {
        std::array<uint8_t, SETUP_PREFIX_BYTES> bytes;
        SERIAL::Writer_ writer(bytes.data(), bytes.size(), "setup prefix overflow");
        if constexpr (std::is_same_v<Packet, s_net_pack_start_game>) {
            writer.Write_Int32(packet.net_host_id);
            writer.Write_Int16(packet.num_connected_players);
            for (int i = 0; i < MAX_PLAYERS; ++i) writer.Write_Int32(packet.net_ids[i]);
        } else {
            writer.Write_Int16(packet.begin_state);
            writer.Write_Uint16(packet.ignored_net_host_id_upper16);
            writer.Write_Int16(packet.ignored_num_connected_players);
            for (int i = 0; i < MAX_PLAYERS; ++i) writer.Write_Int32(packet.network_ids[i]);
        }
        writer.Write_Uint8(packet.random_events);
        writer.Write_Uint8(packet.game_difficulty);
        writer.Write_Int8(packet.number_of_players);
        writer.Write_Uint8(packet.galaxy_size);
        writer.Write_Uint8(packet.galaxy_age);
        writer.Write_Uint8(packet.strategic_combat_flag);
        writer.Write_Uint8(packet.starting_civilization_level);
        writer.Write_Uint8(packet.xenons_exist);
        writer.Write_Bytes(packet.version_string, 50);
        return bytes;
    }

    template<class Packet>
    Packet Read_Setup_Prefix(SERIAL::Reader_& reader) {
        Packet packet{};
        if constexpr (std::is_same_v<Packet, s_net_pack_start_game>) {
            packet.net_host_id = reader.Read_Int32();
            packet.num_connected_players = reader.Read_Int16();
            for (int i = 0; i < MAX_PLAYERS; ++i) packet.net_ids[i] = reader.Read_Int32();
        } else {
            packet.begin_state = reader.Read_Int16();
            packet.ignored_net_host_id_upper16 = reader.Read_Uint16();
            packet.ignored_num_connected_players = reader.Read_Int16();
            for (int i = 0; i < MAX_PLAYERS; ++i) packet.network_ids[i] = reader.Read_Int32();
        }
        packet.random_events = reader.Read_Uint8();
        packet.game_difficulty = reader.Read_Uint8();
        packet.number_of_players = reader.Read_Int8();
        packet.galaxy_size = reader.Read_Uint8();
        packet.galaxy_age = reader.Read_Uint8();
        packet.strategic_combat_flag = reader.Read_Uint8();
        packet.starting_civilization_level = reader.Read_Uint8();
        packet.xenons_exist = reader.Read_Uint8();
        reader.Read_Bytes(packet.version_string, 50);
        return packet;
    }
}
