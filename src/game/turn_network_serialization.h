#pragma once

#include <array>

#include "player_network_serialization.h"

namespace NETPROTO {
    inline constexpr size_t DIPLOMACY_STATE_BYTES =
        2 * (4 + PLAYER_BYTES) + sizeof(s_net_star_surrender_wire::bytes);

    struct s_diplomacy_state {
        int32_t first_slot;
        s_net_player_wire first_player;
        s_net_star_surrender_wire surrender_to;
        int32_t second_slot;
        s_net_player_wire second_player;
    };

    inline std::array<uint8_t, DIPLOMACY_STATE_BYTES> Encode_Diplomacy_State(const s_diplomacy_state& state) {
        std::array<uint8_t, DIPLOMACY_STATE_BYTES> bytes;
        SERIAL::Writer_ writer(bytes.data(), bytes.size(), "diplomacy state overflow");
        writer.Write_Int32(state.first_slot);
        writer.Write_Bytes(state.first_player.bytes, PLAYER_BYTES);
        writer.Write_Bytes(state.surrender_to.bytes, sizeof(state.surrender_to.bytes));
        writer.Write_Int32(state.second_slot);
        writer.Write_Bytes(state.second_player.bytes, PLAYER_BYTES);
        return bytes;
    }

    inline bool Decode_Diplomacy_State(const void* bytes, uint32_t size, s_diplomacy_state& state) {
        if (!bytes || size != DIPLOMACY_STATE_BYTES) return false;
        SERIAL::Reader_ reader(bytes, size, "diplomacy state underflow", true);
        state.first_slot = reader.Read_Int32();
        reader.Read_Bytes(state.first_player.bytes, PLAYER_BYTES);
        reader.Read_Bytes(state.surrender_to.bytes, sizeof(state.surrender_to.bytes));
        state.second_slot = reader.Read_Int32();
        reader.Read_Bytes(state.second_player.bytes, PLAYER_BYTES);
        return !reader.Failed();
    }

    inline constexpr size_t STAR_ORDER_BYTES = 24;

    struct s_star_order {
        uint32_t flags;
        char name[15];
        int32_t officer_index;
        int8_t surrender_to;
    };

    inline void Write_Star_Order(SERIAL::Writer_& writer, const s_star_order& order) {
        writer.Write_Uint32(order.flags);
        writer.Write_Bytes(order.name, sizeof(order.name));
        writer.Write_Int32(order.officer_index);
        writer.Write_Int8(order.surrender_to);
    }

    inline s_star_order Read_Star_Order(SERIAL::Reader_& reader) {
        s_star_order order{};
        order.flags = reader.Read_Uint32();
        reader.Read_Bytes(order.name, sizeof(order.name));
        order.officer_index = reader.Read_Int32();
        order.surrender_to = reader.Read_Int8();
        return order;
    }
}
