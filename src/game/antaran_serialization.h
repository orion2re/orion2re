#pragma once

#include "antaran_progression.h"
#include "serialization.h"

namespace SERIAL {
    inline constexpr size_t ANTARAN_BASE_BYTES = (3 + 3 * HULL_CLASS_COUNT) * sizeof(int16_t) + sizeof(int32_t) + 2;
    inline constexpr size_t ANTARAN_HISTORY_BYTES = 2;
    inline constexpr size_t ANTARAN_SNAPSHOT_BYTES = ANTARAN_BASE_BYTES + ANTARAN_HISTORY_BYTES;

    inline void Write_Antaran_Base(Writer_& writer, const game::s_antaran_progression& antaran) {
        writer.Write_Int16(antaran.attack_pressure);
        writer.Write_Int16(antaran.resource_offensive);
        writer.Write_Int16(antaran.resource_defensive);
        for (auto count : antaran.defensive_ships) writer.Write_Int16(count);
        for (auto count : antaran.offensive_ships) writer.Write_Int16(count);
        for (auto count : antaran.offensive_deployed) writer.Write_Int16(count);
        writer.Write_Uint8(antaran.invasion_check_suppressed);
        writer.Write_Int32(antaran.invasion_stardate);
        writer.Write_Uint8(antaran.attack_notified_mask.To_Byte());
    }

    inline bool Read_Antaran_Base(Reader_& reader, game::s_antaran_progression& antaran) {
        if (!reader.Require(ANTARAN_BASE_BYTES)) return false;
        antaran.attack_pressure = reader.Read_Int16();
        antaran.resource_offensive = reader.Read_Int16();
        antaran.resource_defensive = reader.Read_Int16();
        for (auto& count : antaran.defensive_ships) count = reader.Read_Int16();
        for (auto& count : antaran.offensive_ships) count = reader.Read_Int16();
        for (auto& count : antaran.offensive_deployed) count = reader.Read_Int16();
        antaran.invasion_check_suppressed = reader.Read_Uint8();
        antaran.invasion_stardate = reader.Read_Int32();
        antaran.attack_notified_mask = game::player_bitmap::From_Byte(reader.Read_Uint8());
        return true;
    }

    inline void Write_Antaran_History(Writer_& writer, const game::s_antaran_progression& antaran) {
        writer.Write_Uint8(antaran.offensive_titan_built);
        writer.Write_Uint8(antaran.offensive_limit_exhausted_mask);
    }

    inline bool Read_Antaran_History(Reader_& reader, game::s_antaran_progression& antaran) {
        if (!reader.Require(ANTARAN_HISTORY_BYTES)) return false;
        antaran.offensive_titan_built = reader.Read_Uint8();
        antaran.offensive_limit_exhausted_mask = reader.Read_Uint8();
        return true;
    }
}
