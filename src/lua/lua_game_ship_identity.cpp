#include "pch.h"
using game::current_state;

#include "lua/lua_game_ship_identity.h"

namespace orion2re::lua::game {
    namespace {

        constexpr size_t ship_generation_bytes = MAX_SHIPS * sizeof(uint64_t);
        thread_local uint64_t* scoped_ship_generations_ = nullptr;
        uint64_t ship_world_ = 1;
        uint64_t last_ship_world_ = 1;

        uint64_t* Ship_Generations() {
            return scoped_ship_generations_ == nullptr
                ? current_state.ship_generations.data()
                : scoped_ship_generations_;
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

    s_ship_generation_scope::s_ship_generation_scope(uint64_t* generations)
        : previous_(scoped_ship_generations_) {
        scoped_ship_generations_ = generations;
    }

    s_ship_generation_scope::~s_ship_generation_scope() {
        scoped_ship_generations_ = previous_;
    }

    void Reset_Ship_Generations() {
        memset(Ship_Generations(), 0, ship_generation_bytes);
    }

    bool Advance_Ship_Generation(::game::s_game_state& world, int16_t ship_id) {
        auto* generations = &world == &current_state ? Ship_Generations() : world.ship_generations.data();
        if (ship_id < 0 || ship_id >= MAX_SHIPS ||
            generations[ship_id] == UINT64_MAX) {
            return false;
        }
        ++generations[ship_id];
        return true;
    }

    bool Advance_Ship_Generation(int16_t ship_id) {
        return Advance_Ship_Generation(current_state, ship_id);
    }

    uint64_t Ship_Generation(const ::game::s_game_state& world, int16_t ship_id) {
        return ship_id < 0 || ship_id >= MAX_SHIPS
            ? 0
            : (&world == &current_state ? Ship_Generations()[ship_id] : world.ship_generations[ship_id]);
    }

    uint64_t Ship_Generation(int16_t ship_id) { return Ship_Generation(current_state, ship_id); }

    size_t Ship_Generation_Count() {
        return current_state.ship_slots.size() > MAX_SHIPS ? 0 : current_state.ship_slots.size();
    }

    bool Capture_Ship_Generations(
        uint64_t* generations, size_t capacity, size_t* count) {
        if (generations == nullptr || count == nullptr ||
            Ship_Generation_Count() > capacity) {
            return false;
        }
        *count = Ship_Generation_Count();
        memcpy(generations,
            Ship_Generations(),
            *count * sizeof(uint64_t));
        return true;
    }

    bool Restore_Ship_Generations(
        const uint64_t* generations, size_t count) {
        if ((count != 0 && generations == nullptr) || count > MAX_SHIPS ||
            count != Ship_Generation_Count()) {
            return false;
        }
        Reset_Ship_Generations();
        memcpy(Ship_Generations(),
            generations,
            count * sizeof(uint64_t));
        return true;
    }

    bool Capture_Ship_Generation_State(
        uint64_t* generations, size_t count) {
        if (generations == nullptr || count != MAX_SHIPS) {
            return false;
        }
        memcpy(generations, Ship_Generations(), ship_generation_bytes);
        return true;
    }

    bool Restore_Ship_Generation_State(
        const uint64_t* generations, size_t count) {
        if (generations == nullptr || count != MAX_SHIPS) {
            return false;
        }
        memcpy(Ship_Generations(), generations, ship_generation_bytes);
        return true;
    }

    void Restore_Legacy_Ship_Generations() {
        Reset_Ship_Generations();
        for (size_t index = 0; index < Ship_Generation_Count(); ++index) {
            Ship_Generations()[index] = 1;
        }
    }

} // namespace orion2re::lua::game
