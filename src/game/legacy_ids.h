#pragma once

#include "object_ids.h"

namespace legacy_world {
    constexpr game::id_player Decode_Player_Slot(int value) {
        return value < 0 ? game::NO_PLAYER : game::id_player{static_cast<uint32_t>(value)};
    }
    constexpr int Encode_Player_Slot(game::id_player value) {
        return value.id > INT32_MAX ? -1 : static_cast<int>(value.id);
    }
} // namespace legacy_world
