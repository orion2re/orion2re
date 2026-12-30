#include "pch.h"

#include "config/mod_manager.h"

namespace config {
    const s_loaded_mod* Find_Loaded_Mod(std::string_view) {
        return nullptr;
    }
} // namespace config

namespace MOX {
    int16_t cur_combat_x;

    s_settings settings = {};




    s_colony* colony = nullptr;
} // namespace MOX

namespace REPORT {
} // namespace REPORT

namespace EVENTS {
} // namespace EVENTS

namespace MSG_ {
} // namespace MSG_


namespace INITSHIP {
    void Load_Doom_Star_Ship_Design(game::s_game_state&,
        game::id_player player, s_ship_design* design, bool strategic_combat, int16_t, int32_t, int16_t) {
        memset(design, 0, sizeof(*design));
        design->size = SHIP_SIZE_DOOM_STAR;
        design->ship_type = SHIP_TYPE_COMBAT;
        design->previous_owner = factions::From_Player(player);
        design->picture_num = strategic_combat ? 0x2B : 0;
    }
} // namespace INITSHIP

namespace exitm {
    [[noreturn]] void __cdecl Exit_With_Message(const char*) {
        std::abort();
    }
} // namespace exitm
