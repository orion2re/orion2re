#pragma once

#include "entity_allocation.h"
#include "serialization.h"

namespace SERIAL {
    inline constexpr uint32_t CREATION_ALLOWANCES_BYTES = 1 + 2 * sizeof(uint32_t) + (2 * MAX_PLAYERS + 1) * sizeof(uint16_t);

    inline void Write_Creation_Allowances(Writer_& writer, const game::s_multiplayer_creation_budget& creation) {
        writer.Write_Uint8(creation.enabled);
        writer.Write_Uint32(creation.ship_id_floor);
        writer.Write_Uint32(creation.colony_id_floor);
        for (auto credit : creation.ships) writer.Write_Uint16(credit);
        writer.Write_Uint16(creation.nonplayer_ships);
        for (auto credit : creation.colonies) writer.Write_Uint16(credit);
    }

    inline bool Read_Creation_Allowances(Reader_& reader, game::id_player peer, game::s_multiplayer_creation_budget& result) {
        if (!reader.Require(CREATION_ALLOWANCES_BYTES)) return false;
        const auto enabled = reader.Read_Uint8();
        if (enabled > 1) return false;
        game::s_multiplayer_creation_budget creation;
        creation.enabled = enabled;
        if (enabled) creation.peer = peer;
        creation.ship_id_floor = reader.Read_Uint32();
        creation.colony_id_floor = reader.Read_Uint32();
        for (auto& credit : creation.ships) credit = reader.Read_Uint16();
        creation.nonplayer_ships = reader.Read_Uint16();
        for (auto& credit : creation.colonies) credit = reader.Read_Uint16();
        if (reader.Failed() || (!enabled && creation != game::s_multiplayer_creation_budget{})) return false;
        result = creation;
        return true;
    }
}
