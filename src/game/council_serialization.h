#pragma once

#include "council_progression.h"
#include "serialization.h"

namespace SERIAL {
    inline constexpr size_t COUNCIL_BYTES = 2 * sizeof(int16_t);

    inline void Write_Council(Writer_& writer, const game::s_council_progression& council) {
        writer.Write_Int16(static_cast<int16_t>(council.phase));
        writer.Write_Int16(council.next_meeting_turn);
    }

    inline bool Read_Council(Reader_& reader, game::s_council_progression& council) {
        if (!reader.Require(COUNCIL_BYTES)) return false;
        council.phase = static_cast<game::e_council_phase>(reader.Read_Int16());
        council.next_meeting_turn = reader.Read_Int16();
        return true;
    }
}
