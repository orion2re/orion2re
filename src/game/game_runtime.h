#pragma once

#include "aidata_state.h"
#include "game_state.h"
#include "config/config_loader.h"
#include "config/config_snapshot.h"
#include "lua/lua_registry.h"

namespace orion2re::lua {
    struct s_lua_mod_runtime_set;
}

namespace game {
    struct s_ruleset_context {
        config::s_active_config config;
        config::s_active_config launch_config;
        config::s_cfg_document launch_document;
        bool loaded_game_config = false;
        bool ready = false;
        mutable config::s_prepared_config_snapshot save_cache;
        mutable config::s_prepared_config_snapshot sync_cache;
        mutable std::vector<uint8_t> identity_cache;

        void Invalidate_Caches() {
            save_cache.bytes.clear();
            sync_cache.bytes.clear();
            identity_cache.clear();
        }
    };

    struct s_game_lua_runtime {
        orion2re::lua::s_lua_registry registry;
        std::unique_ptr<orion2re::lua::s_lua_mod_runtime_set,
            void (*)(orion2re::lua::s_lua_mod_runtime_set*)> mods{nullptr, nullptr};
    };

    struct s_game_runtime {
        s_ruleset_context ruleset;
        s_game_lua_runtime lua;
        AIDATA::s_state ai{}; // Derived turn data; not saved or replicated.
    };

    inline s_game_runtime& Ensure_Game_Runtime(s_game& game) {
        if (!game.runtime) {
            game.runtime = {new s_game_runtime, [](s_game_runtime* runtime) { delete runtime; }};
        }
        return *game.runtime;
    }

    inline void Reset_AI_State(s_game& game) {
        if (game.runtime) AIDATA::Reset(game.runtime->ai);
    }
}
