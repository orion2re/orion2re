#include "lua/lua_network.h"
#include "lua/lua_mod_runtime.h"
#include "game/game_runtime.h"
#include "game/config_refresh.h"

namespace TEST_LUA_NETWORK {
    bool network_lua_enabled;
    bool queued_load_state;
    bool capture_regular_state;
    int prepared_payload_count;
    int32_t world_date_at_prepare;
    int32_t candidate_date_at_prepare;
    int32_t world_date_at_refresh;
    uint32_t native_ship_count_at_prepare;
    int32_t world_date_at_commit;
    bool authority_allowed = true;
    int authority_calls;
    int32_t authority_host = -1;
    int32_t authority_local = -1;

    void Set_Network_Lua_Enabled_(bool enabled) {
        network_lua_enabled = enabled;
    }

    void Set_Queued_Load_State_(bool queued) {
        queued_load_state = queued;
    }

    void Set_Capture_Regular_State_(bool capture) { capture_regular_state = capture; }

    int Prepared_Payload_Count_() {
        return prepared_payload_count;
    }
} // namespace TEST_LUA_NETWORK

namespace orion2re::lua {
    struct s_lua_network_state_transaction {};

    bool Network_Lua_Enabled(const ::game::s_game&) {
        return TEST_LUA_NETWORK::network_lua_enabled;
    }

    bool Capture_Lua_Network_Payload(
        const ::game::s_game&,
        void* buffer,
        uint32_t capacity,
        uint32_t* size,
        uint32_t* flags,
        std::string*) {
        if ((!TEST_LUA_NETWORK::queued_load_state && !TEST_LUA_NETWORK::capture_regular_state) ||
            buffer == nullptr || capacity == 0 ||
            size == nullptr || flags == nullptr) {
            return false;
        }
        *static_cast<uint8_t*>(buffer) = 0xA5;
        *size = 1;
        *flags = TEST_LUA_NETWORK::queued_load_state ? LUA_NETWORK_PAYLOAD_SAVED_STATE : 0;
        TEST_LUA_NETWORK::queued_load_state = false;
        return true;
    }

    bool Capture_Lua_Network_State(const ::game::s_game& owner,
        void* buffer, uint32_t capacity, uint32_t* size, std::string* diagnostic) {
        if (!owner.runtime || !buffer || capacity == 0 || !size) {
            if (diagnostic) *diagnostic = "world has no bound Lua runtime";
            return false;
        }
        *static_cast<uint8_t*>(buffer) = 0xA5;
        *size = 1;
        return true;
    }

    bool Has_Queued_Lua_Network_Load_State() {
        return TEST_LUA_NETWORK::queued_load_state;
    }

    bool Has_Pending_Lua_Network_Setup() {
        return false;
    }

    void Reset_Lua_Network_Session() {
        TEST_LUA_NETWORK::network_lua_enabled = false;
        TEST_LUA_NETWORK::queued_load_state = false;
        TEST_LUA_NETWORK::prepared_payload_count = 0;
        TEST_LUA_NETWORK::capture_regular_state = false;
        TEST_LUA_NETWORK::world_date_at_prepare = -1;
        TEST_LUA_NETWORK::candidate_date_at_prepare = -1;
        TEST_LUA_NETWORK::world_date_at_refresh = -1;
        TEST_LUA_NETWORK::native_ship_count_at_prepare = 0;
        TEST_LUA_NETWORK::world_date_at_commit = -1;
        TEST_LUA_NETWORK::authority_allowed = true;
        TEST_LUA_NETWORK::authority_calls = 0;
        TEST_LUA_NETWORK::authority_host = -1;
        TEST_LUA_NETWORK::authority_local = -1;
    }

    bool Prepare_Lua_Gameplay_Host_Authority(::game::s_game&, int32_t host, int32_t local, std::string* diagnostic) {
        ++TEST_LUA_NETWORK::authority_calls;
        TEST_LUA_NETWORK::authority_host = host;
        TEST_LUA_NETWORK::authority_local = local;
        if (!TEST_LUA_NETWORK::authority_allowed && diagnostic != nullptr) {
            *diagnostic = "Lua authority rejected";
        }
        return TEST_LUA_NETWORK::authority_allowed;
    }

    bool Process_Lua_Network_Setup_Offer(::game::s_game&, const void*,
        uint32_t,
        e_lua_network_setup_kind,
        void*,
        uint32_t,
        uint32_t*) {
        return false;
    }

    bool Commit_Lua_Network_Setup(::game::s_game&, e_lua_network_setup_kind,
        const void*,
        uint32_t,
        uint32_t,
        std::string*) {
        return false;
    }

    bool Has_Lua_Network_Setup_Commit(
        const void*, uint32_t, uint32_t) {
        return false;
    }

    void Discard_Pending_Lua_Network_Setup() {}

    const s_lua_mod_runtime_set* Get_Active_Mod_Runtimes(const ::game::s_game&) {
        return nullptr;
    }

    bool Check_Network_Mod_Runtime_Compatibility(
        const s_lua_mod_runtime_set*, std::string*) {
        return false;
    }

    bool Prepare_Lua_Network_Payload(::game::s_game&,
        const void* buffer,
        uint32_t size,
        uint32_t flags,
        ::game::s_game_state& candidate,
        s_lua_network_state_transaction** transaction,
        bool* committed,
        std::string* diagnostic) {
        TEST_LUA_NETWORK::world_date_at_prepare = ::game::current_state.stardate;
        TEST_LUA_NETWORK::candidate_date_at_prepare = candidate.stardate;
        TEST_LUA_NETWORK::native_ship_count_at_prepare = static_cast<uint32_t>(candidate.ship_slots.size());
        if (buffer == nullptr || size != 1 || (flags & ~LUA_NETWORK_PAYLOAD_SAVED_STATE) != 0 ||
            *static_cast<const uint8_t*>(buffer) != 0xA5 ||
            transaction == nullptr || committed == nullptr) {
            if (diagnostic) *diagnostic = "invalid test Lua payload";
            return false;
        }
        static s_lua_network_state_transaction regular_payload;
        *committed = flags == LUA_NETWORK_PAYLOAD_SAVED_STATE;
        *transaction = *committed ? nullptr : &regular_payload;
        ++TEST_LUA_NETWORK::prepared_payload_count;
        return true;
    }

    void Commit_Lua_Network_State(::game::s_game_state&,
        s_lua_network_state_transaction** transaction) {
        if (transaction != nullptr && *transaction != nullptr) {
            TEST_LUA_NETWORK::world_date_at_commit = ::game::current_state.stardate;
            *transaction = nullptr;
        }
    }

    void Discard_Lua_Network_State(
        s_lua_network_state_transaction**) {
    }

} // namespace orion2re::lua

namespace CONFIG_REFRESH {
    void Refresh_After_Config_Reload(game::s_game&, const bool*) {
        TEST_LUA_NETWORK::world_date_at_refresh = game::current_state.stardate;
    }
}