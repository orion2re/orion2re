#include "lua/lua_game_state.h"
#include <cstdint>

namespace orion2re::lua::game {

    int Install_Game_State_Api(lua_State*) {
        return 0;
    }

} // namespace orion2re::lua::game

namespace orion2re::lua::game::internal {
    void Seal_Snapshot(lua_State*) {}
    const char* Technology_Field_Key(std::int16_t) { return nullptr; }
    bool Resolve_Technology_Application_Id(const char*, std::int16_t*) { return false; }
}