#pragma once

#include <cstddef>

#include "player_bitmap.h"
#include "serialization.h"

namespace SERIAL {
    // Pre-v9 saves and O2P5 packets store one flag byte per slot.
    inline constexpr std::size_t LEGACY_PLAYER_CONTACT_BYTES = 8;

    inline void Write_Legacy_Player_Contact(Writer_& writer, game::player_bitmap contact) {
        for (uint32_t slot = 0; slot < LEGACY_PLAYER_CONTACT_BYTES; ++slot) {
            writer.Write_Uint8(contact.test_slot(slot) ? 1 : 0);
        }
    }

    inline game::player_bitmap Read_Legacy_Player_Contact(Reader_& reader) {
        game::player_bitmap contact;
        for (uint32_t slot = 0; slot < LEGACY_PLAYER_CONTACT_BYTES; ++slot) {
            // Accept noncanonical flags as true (as legacy truth tests did).
            // The runtime has no separate nonzero-but-not-one contact state.
            contact.set_slot(slot, reader.Read_Uint8() != 0);
        }
        return contact;
    }
}
