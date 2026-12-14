#pragma once

#include "galaxy_geometry.h"
#include "serialization.h"

namespace SERIAL {
    inline constexpr size_t NEBULA_BYTES = 2 * sizeof(int16_t) + sizeof(int8_t);

    inline void Write_Nebula(Writer_& writer, const s_nebula& nebula) {
        writer.Write_Int16(nebula.x);
        writer.Write_Int16(nebula.y);
        writer.Write_Int8(nebula.type);
    }

    inline bool Read_Nebula(Reader_& reader, s_nebula& nebula) {
        if (!reader.Require(NEBULA_BYTES)) return false;
        nebula = {reader.Read_Int16(), reader.Read_Int16(), reader.Read_Int8()};
        return true;
    }
}
