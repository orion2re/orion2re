#pragma once

#include "history_metadata.h"
#include "serialization.h"

namespace SERIAL {
    inline constexpr size_t HISTORY_METADATA_BYTES = 6 * sizeof(int16_t);

    inline void Write_History_Metadata(Writer_& writer, const game::s_history_metadata& history) {
        writer.Write_Int16(history.legacy_word);
        writer.Write_Int16(history.next_sample);
        writer.Write_Int16(history.population_scale);
        writer.Write_Int16(history.production_scale);
        writer.Write_Int16(history.fleet_scale);
        writer.Write_Int16(history.technology_scale);
    }

    inline bool Read_History_Metadata(Reader_& reader, game::s_history_metadata& history) {
        if (!reader.Require(HISTORY_METADATA_BYTES)) return false;
        history = {
            .legacy_word = reader.Read_Int16(),
            .next_sample = reader.Read_Int16(),
            .population_scale = reader.Read_Int16(),
            .production_scale = reader.Read_Int16(),
            .fleet_scale = reader.Read_Int16(),
            .technology_scale = reader.Read_Int16(),
        };
        return true;
    }
}
