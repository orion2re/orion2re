#include "pch.h"

#include "lua/lua_game_ship_identity.h"

namespace orion2re::lua::game {
    namespace {

        constexpr size_t ship_generation_bytes = MAX_SHIPS * sizeof(uint64_t);
        thread_local uint64_t* scoped_ship_generations_ = nullptr;
        thread_local const uint64_t* scoped_generation_target_ = nullptr;
        uint64_t ship_world_ = 1;
        uint64_t last_ship_world_ = 1;

        template <class World>
        auto Ship_Generations(World& world) -> decltype(world.ship_generations.data()) {
            auto* generations = world.ship_generations.data();
            return scoped_ship_generations_ != nullptr && generations == scoped_generation_target_
                ? scoped_ship_generations_ : generations;
        }

        size_t Ship_Generation_Count(const ::game::s_game_state& world) {
            return world.ship_slots.size() > MAX_SHIPS ? 0 : world.ship_slots.size();
        }

    } // namespace

    uint64_t Ship_World() {
        return ship_world_;
    }

    uint64_t Reserve_Ship_World() { return ++last_ship_world_; }

    void Advance_Ship_World() { ship_world_ = Reserve_Ship_World(); }

    void Restore_Ship_World(uint64_t world) {
        ship_world_ = world;
    }

    s_ship_generation_scope::s_ship_generation_scope(const ::game::s_game_state& world, uint64_t* generations)
        : previous_(scoped_ship_generations_), previous_target_(scoped_generation_target_) {
        scoped_ship_generations_ = generations;
        scoped_generation_target_ = world.ship_generations.data();
    }

    s_ship_generation_scope::~s_ship_generation_scope() {
        scoped_ship_generations_ = previous_;
        scoped_generation_target_ = previous_target_;
    }

    void Reset_Ship_Generations(::game::s_game_state& world) {
        memset(Ship_Generations(world), 0, ship_generation_bytes);
    }

    bool Advance_Ship_Generation(::game::s_game_state& world, int16_t ship_id) {
        auto* generations = Ship_Generations(world);
        if (ship_id < 0 || ship_id >= MAX_SHIPS ||
            generations[ship_id] == UINT64_MAX) {
            return false;
        }
        ++generations[ship_id];
        return true;
    }

    uint64_t Ship_Generation(const ::game::s_game_state& world, int16_t ship_id) {
        return ship_id < 0 || ship_id >= MAX_SHIPS
            ? 0
            : Ship_Generations(world)[ship_id];
    }

    bool Restore_Ship_Generations(::game::s_game_state& world,
        const uint64_t* generations, size_t count) {
        if ((count != 0 && generations == nullptr) || count > MAX_SHIPS ||
            count != Ship_Generation_Count(world)) {
            return false;
        }
        Reset_Ship_Generations(world);
        memcpy(Ship_Generations(world),
            generations,
            count * sizeof(uint64_t));
        return true;
    }

    bool Capture_Ship_Generation_State(const ::game::s_game_state& world,
        uint64_t* generations, size_t count) {
        if (generations == nullptr || count != MAX_SHIPS) {
            return false;
        }
        memcpy(generations, Ship_Generations(world), ship_generation_bytes);
        return true;
    }

    bool Restore_Ship_Generation_State(::game::s_game_state& world,
        const uint64_t* generations, size_t count) {
        if (generations == nullptr || count != MAX_SHIPS) {
            return false;
        }
        memcpy(Ship_Generations(world), generations, ship_generation_bytes);
        return true;
    }

    void Restore_Legacy_Ship_Generations(::game::s_game_state& world) {
        Reset_Ship_Generations(world);
        for (size_t index = 0; index < Ship_Generation_Count(world); ++index) {
            Ship_Generations(world)[index] = 1;
        }
    }

} // namespace orion2re::lua::game
