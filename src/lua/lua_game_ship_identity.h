#ifndef ORION2RE_LUA_GAME_SHIP_IDENTITY_H
#define ORION2RE_LUA_GAME_SHIP_IDENTITY_H

#include <cstddef>
#include <cstdint>

namespace game { struct s_game_state; }

namespace orion2re::lua::game {

    uint64_t Reserve_Ship_World();
    void Advance_Ship_World();
    uint64_t Ship_World();
    void Restore_Ship_World(uint64_t world);

    void Reset_Ship_Generations(::game::s_game_state& world);
    bool Advance_Ship_Generation(::game::s_game_state& world, int16_t ship_id);
    uint64_t Ship_Generation(const ::game::s_game_state& world, int16_t ship_id);
    bool Restore_Ship_Generations(::game::s_game_state& world,
        const uint64_t* generations, size_t count);
    bool Capture_Ship_Generation_State(const ::game::s_game_state& world,
        uint64_t* generations, size_t count);
    bool Restore_Ship_Generation_State(::game::s_game_state& world,
        const uint64_t* generations, size_t count);
    void Restore_Legacy_Ship_Generations(::game::s_game_state& world);

} // namespace orion2re::lua::game

#endif