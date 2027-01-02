#include "pch.h"

#include "config/config_loader.h"
#include "config/config_snapshot.h"
#include "game/game_runtime.h"

namespace TEST_CONFIG_SNAPSHOT {
    int commit_count;
    config::s_config_state committed_state;
    std::vector<config::s_mod_requirement> required_mods;
    bool reapply_succeeds = true;
    std::string reapply_error;
} // namespace TEST_CONFIG_SNAPSHOT

namespace config {

    bool Commit_Config_Snapshot(game::s_game&, const s_config_snapshot_descriptor*,
        const s_config_state* state,
        s_cfg_diagnostic*) {
        ++TEST_CONFIG_SNAPSHOT::commit_count;
        TEST_CONFIG_SNAPSHOT::committed_state = *state;
        return true;
    }

    bool Reapply_Config_Snapshot(game::s_game&, const std::vector<s_mod_requirement>& required_mods,
        const s_config_snapshot_descriptor*,
        const s_config_state* state,
        s_cfg_diagnostic* diagnostic,
        const orion2re::lua::s_lua_save_snapshot*,
        bool (*)(const orion2re::lua::s_lua_save_snapshot*, std::string*)) {
        if (!TEST_CONFIG_SNAPSHOT::reapply_succeeds) {
            diagnostic->message = TEST_CONFIG_SNAPSHOT::reapply_error;
            return false;
        }
        ++TEST_CONFIG_SNAPSHOT::commit_count;
        TEST_CONFIG_SNAPSHOT::committed_state = *state;
        TEST_CONFIG_SNAPSHOT::required_mods = required_mods;
        return true;
    }

    const s_active_config* Get_Active_Config(const game::s_game& owner) {
        return owner.runtime ? &owner.runtime->ruleset.config : nullptr;
    }

    bool Get_Prepared_Active_Config_Snapshot(const game::s_game& owner,
        const s_config_snapshot_descriptor* descriptor,
        const s_prepared_config_snapshot** snapshot,
        s_cfg_diagnostic* diagnostic) {
        return owner.runtime && Get_Prepared_Config_Snapshot(owner.runtime->ruleset, descriptor, snapshot, diagnostic);
    }

    bool Get_Prepared_Config_Snapshot(const game::s_ruleset_context& ruleset,
        const s_config_snapshot_descriptor* descriptor,
        const s_prepared_config_snapshot** snapshot, s_cfg_diagnostic*) {
        auto& prepared = ruleset.save_cache;
        if (snapshot == nullptr ||
            !Prepare_Config_Snapshot(descriptor,
                &ruleset.config.baseline.effective.state,
                &ruleset.config.required_mods,
                &prepared)) {
            return false;
        }
        *snapshot = &prepared;
        return true;
    }

    bool Get_Canonical_Active_Config_Identity(const game::s_game& owner,
        const std::vector<uint8_t>** identity,
        s_cfg_diagnostic* diagnostic) {
        return owner.runtime && Get_Canonical_Config_Identity(owner.runtime->ruleset, identity, diagnostic);
    }

    bool Get_Canonical_Config_Identity(const game::s_ruleset_context&,
        const std::vector<uint8_t>** identity, s_cfg_diagnostic*) {
        static const std::vector<uint8_t> serialization = {'O', '2', 'C', 'I'};
        if (identity == nullptr) return false;
        *identity = &serialization;
        return true;
    }

} // namespace config