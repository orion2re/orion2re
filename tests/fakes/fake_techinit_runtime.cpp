#include "pch.h"

#include <string>

#include "game/arena.h"
#include "lua/lua_game.h"

namespace {
    auto& players = game::current_state.players;
    std::string tech_name_block;
    arena::s_arena* string_arena;
    int reload_count;
    int resource_request_count;
    uint32_t random_count;
    int16_t granted_apps[TECHINIT::POSTWARP_TECH_COUNT];
    int16_t grant_coordinates[TECHINIT::POSTWARP_TECH_COUNT];
    int grant_count;
}

namespace TEST_TECHINIT {
    void Set_Tech_Name_Block_(const std::string& value) {
        tech_name_block = value;
    }

    char* Copy_Config_String_(const char* value) {
        if (string_arena == nullptr) {
            string_arena = arena::Create();
        }
        return arena::Copy_String(string_arena, value);
    }

    int Reload_Count_() {
        return reload_count;
    }

    int Resource_Request_Count_() {
        return resource_request_count;
    }

    int Grant_Count_() {
        return grant_count;
    }

    int16_t Granted_App_(int index) {
        return granted_apps[index];
    }

    int16_t Grant_Coordinate_(int index) {
        return grant_coordinates[index];
    }

    void Reset_() {
        if (string_arena != nullptr) {
            arena::Release(string_arena);
            string_arena = nullptr;
        }
        tech_name_block.clear();
        reload_count = 0;
        resource_request_count = 0;
        random_count = 0;
        grant_count = 0;
        MOX::cur_combat_x = 0;
        memset(granted_apps, 0, sizeof(granted_apps));
        players = ::player_roster::Make_Roster();
        memset(&MOX::settings, 0, sizeof(MOX::settings));
        game::current_state.rules = {};
        game::current_state.player_count = 1;
    }
}

namespace CONFIG_REFRESH {
    void Request_Resource_Reload() {
        ++resource_request_count;
    }
}

namespace orion2re::lua::game {
    bool Technology_Setup(::game::s_game&, const s_technology_setup_event*,
        std::string*) {
        return true;
    }
} // namespace orion2re::lua::game

namespace config {
    bool Is_Active_String(const char* value) {
        return arena::Contains(string_arena, value);
    }
}

namespace farload {
    void* __cdecl Far_Reload(const char*, int32_t, void*) {
        ++reload_count;
        return tech_name_block.data();
    }
}

namespace LOADER {
    void __cdecl Load_Player_Special_Names() {
    }
}

namespace RUSS {
    void __cdecl Mox_Update() {
    }
}

namespace game_random {
    uint32_t Random(game::s_game_state&, uint32_t max_val) { return Random(max_val); }

    uint32_t __cdecl Random(uint32_t max_val) {
        if (max_val == 0) {
            return 1;
        }
        return random_count++ % max_val + 1;
    }
}

namespace newtech {
    s_research_context Installed_Research_Context() { return {}; }
    int16_t Choose_Tech_Application(game::s_game_state&, game::id_player, const s_research_context&) {
        return 1;
    }
}

namespace INITSHIP {
    int16_t Best_Warp_Drive(game::owner_slot) {
        return 0;
    }
    int16_t Best_Warp_Drive(const game::s_game_state&, game::owner_slot owner) { return Best_Warp_Drive(owner); }

    int16_t __cdecl Calc_Player_FTL_Speed(game::id_player) {
        return 0;
    }
    int16_t Calc_Player_FTL_Speed(const game::s_game_state&, game::id_player player) { return Calc_Player_FTL_Speed(player); }
}


namespace MOX {
    int16_t cur_combat_x;
    int16_t first_field_in_group[10] = {
        0, 18, 55, 57, 29, 7, 22, 28, 10, 74};

    s_settings settings = {};
    [[maybe_unused]] const bool initial_player_count = [] { game::current_state.player_count = 1; return true; }();
    void* techname_seg;
}

namespace COLCALC {
    int16_t __cdecl Colony_Empire_Base_Food2_Produced(
        const s_colony*, game::id_player, int16_t, s_colony_job_production*) {
        return 0;
    }

    int16_t __cdecl Colony_Empire_Base_Industry_Produced(
        const s_colony*, game::id_player, int16_t, s_colony_job_production*) {
        return 0;
    }

    int16_t __cdecl Colony_Empire_Base_Research_Produced(
        const s_colony*, game::id_player, int16_t, s_colony_job_production*) {
        return 0;
    }

    void Player_Gets_Tech_App(game::s_game_state&, s_player* player, int16_t tech_app_id, const game::s_tech_grant_context& context) {
        grant_coordinates[grant_count] = context.combat_x;
        granted_apps[grant_count++] = tech_app_id;
        player->tech_applications[tech_app_id] = TECH_RESEARCH_STATUS_RESEARCHED;
        player->got_new_app = 1;
        ++MOX::cur_combat_x;
    }
} // namespace COLCALC
