#include "config_loader.h"

#include <string>
#include <utility>
#include <vector>

#include "config/cfg_parser.h"
#include "config/config_profile.h"
#include "config/config_decode.h"
#include "config/config_identity.h"
#include "config/config_snapshot.h"
#include "config/mod_manager.h"
#include "game/serialization.h"
#include "game/config_refresh.h"
#include "game/vfs.h"
#include "lua/lua_mod_runtime.h"
#include "lua/lua_save.h"
#include "game/game_runtime.h"

namespace config {
    struct s_network_config_candidate {
        s_config_with_mods_transaction* transaction = nullptr;
    };

    namespace {
        enum e_document_source {
            DOCUMENT_VFS,
            DOCUMENT_DATA,
            DOCUMENT_WRITABLE,
        };

        constexpr size_t CONFIG_MAX_INCLUDE_DEPTH = 64;
        constexpr size_t CONFIG_MAX_FILE_SIZE = 16 * 1024 * 1024;
        constexpr size_t CONFIG_MAX_PATH = 1024;
        struct s_document_cache {
            s_cfg_document document;
            std::vector<std::pair<std::string, std::string>> sources;
        };
        std::unordered_map<std::string, s_document_cache> document_cache;
        uint64_t next_source_revision = 1;

        struct s_include_frame {
            std::string path;
        };

        struct s_loader {
            std::vector<s_include_frame> stack;
            s_cfg_document flattened;
            s_cfg_diagnostic* diagnostic = nullptr;
            std::vector<std::pair<std::string, std::string>> sources;
        };

        bool Fail(s_loader* loader, const s_source_location& location, const std::string& message) {
            loader->diagnostic->location = location;
            loader->diagnostic->message = message;
            return false;
        }

        bool Canonicalize_Path(const std::string& path, std::string* canonical) {
            char buffer[CONFIG_MAX_PATH];
            if (vfs::Canonicalize_Asset_Path(path.c_str(), buffer, sizeof(buffer)) == 0) {
                return false;
            }
            *canonical = buffer;
            return true;
        }

        std::string Directory(const std::string& path) {
            const size_t slash = path.rfind('/');
            return slash == std::string::npos ? std::string() : path.substr(0, slash);
        }

        bool Resolve_Include(const std::string& current_path, const s_cfg_token& token, std::string* resolved) {
            const std::string directory = Directory(current_path);
            const std::string combined = directory.empty() ? token.value : directory + "/" + token.value;
            return Canonicalize_Path(combined, resolved);
        }

        s_vfs_file* Open_Document(const std::string& path, e_document_source source, bool* exists) {
            if (source != DOCUMENT_VFS) {
                return vfs::Open_Config_Layer(source == DOCUMENT_DATA ? vfs::CONFIG_LAYER_DATA : vfs::CONFIG_LAYER_WRITABLE,
                    path.c_str(),
                    exists);
            }
            s_vfs_file* file = vfs::fopen(path.c_str(), "rb", vfs::VFS_ALLOW_MISSING);
            *exists = file != nullptr || vfs::File_Exists(path.c_str()) != 0;
            return file;
        }

        std::string Document_Label(const std::string& path, e_document_source layer) {
            if (layer == DOCUMENT_DATA) return "data/" + path;
            if (layer == DOCUMENT_WRITABLE) return "writable/" + path;
            return path;
        }

        bool Read_File(s_loader* loader, const std::string& path, const s_source_location& location, std::string* source, e_document_source layer = DOCUMENT_VFS) {
            bool exists;
            s_vfs_file* file = Open_Document(path, layer, &exists);
            if (file == nullptr) {
                return Fail(loader, location, (exists ? "unable to open configuration file: '" : "configuration file not found: '") + path + "'");
            }
            const int32_t size = vfs::fsize(file);
            if (size < 0 || static_cast<size_t>(size) > CONFIG_MAX_FILE_SIZE) {
                vfs::fclose(file);
                return Fail(loader, location, "configuration file has an invalid size: '" + path + "'");
            }
            source->resize(static_cast<size_t>(size));
            const size_t count = source->empty() ? 0 : vfs::fread(source->data(), 1, source->size(), file);
            const int32_t close_result = vfs::fclose(file);
            if (count != source->size() || close_result != 0) {
                return Fail(loader, location, "unable to read configuration file: '" + path + "'");
            }
            return true;
        }

        std::string Include_Chain(const s_loader* loader, size_t cycle_start, const std::string& repeated_path) {
            std::string chain;
            for (size_t index = cycle_start; index < loader->stack.size(); ++index) {
                if (!chain.empty()) {
                    chain += " -> ";
                }
                chain += loader->stack[index].path;
            }
            chain += " -> " + repeated_path;
            return chain;
        }

        bool Load_Recursive(s_loader* loader, const std::string& path, const s_source_location& include_location, e_document_source layer = DOCUMENT_VFS) {
            if (loader->stack.size() >= CONFIG_MAX_INCLUDE_DEPTH) {
                return Fail(loader, include_location, "include depth exceeds 64 files");
            }
            for (size_t index = 0; index < loader->stack.size(); ++index) {
                if (loader->stack[index].path == path) {
                    return Fail(loader, include_location, "include cycle: " + Include_Chain(loader, index, path));
                }
            }

            std::string source;
            if (!Read_File(loader, path, include_location, &source, layer)) {
                return false;
            }
            loader->sources.emplace_back(path, source);
            s_cfg_document document;
            const std::string label = Document_Label(path, layer);
            if (!Parse_Cfg(label.c_str(), source.data(), source.size(), &document, loader->diagnostic)) {
                return false;
            }

            s_include_frame frame;
            frame.path = path;
            loader->stack.push_back(std::move(frame));
            for (s_cfg_statement& statement : document.statements) {
                if (statement.kind == CFG_STATEMENT_STOP) {
                    break;
                }
                if (statement.kind == CFG_STATEMENT_INCLUDE) {
                    std::string include_path;
                    if (!Resolve_Include(path, statement.argument, &include_path)) {
                        loader->stack.pop_back();
                        return Fail(loader, statement.argument.location, "invalid include path '" + statement.argument.value + "'");
                    }
                    if (!Load_Recursive(loader, include_path, statement.argument.location)) {
                        loader->stack.pop_back();
                        return false;
                    }
                } else {
                    loader->flattened.statements.push_back(std::move(statement));
                }
            }
            loader->stack.pop_back();
            return true;
        }

        bool Load_Document_From(const std::string& entry_path, s_cfg_document* document, s_cfg_diagnostic* diagnostic, e_document_source layer) {
            s_loader loader;
            loader.diagnostic = diagnostic;
            const std::string cache_key = std::to_string(layer) + ":" + entry_path;
            const auto cached = document_cache.find(cache_key);
            if (cached != document_cache.end()) {
                bool unchanged = true;
                bool first = true;
                for (const auto& prior : cached->second.sources) {
                    std::string source;
                    s_source_location location;
                    location.source = prior.first;
                    if (!Read_File(&loader, prior.first, location, &source, first ? layer : DOCUMENT_VFS) || source != prior.second) {
                        unchanged = false;
                        break;
                    }
                    first = false;
                }
                if (unchanged) {
                    *document = cached->second.document;
                    return true;
                }
                *diagnostic = {};
            }
            s_source_location entry_location;
            entry_location.source = Document_Label(entry_path, layer);
            if (!Load_Recursive(&loader, entry_path, entry_location, layer)) {
                return false;
            }
            *document = std::move(loader.flattened);
            document->source_revision = next_source_revision++;
            document_cache[cache_key] = {*document, std::move(loader.sources)};
            return true;
        }

        bool Load_Document(const std::string& entry_path, s_cfg_document* document, s_cfg_diagnostic* diagnostic) {
            return Load_Document_From(entry_path, document, diagnostic, DOCUMENT_VFS);
        }

        bool Load_Startup_Document(const std::string& entry_path,
            s_cfg_document* document,
            s_cfg_diagnostic* diagnostic,
            bool require_entry = false,
            bool* loaded = nullptr) {
            // Startup config is read before any new mount transaction can clear stale listings.
            Clear_Directory_Indexes();
            *document = {};
            bool found_any = false;
            const auto append = [&](const std::string& path, e_document_source layer, bool required) {
                bool exists;
                s_vfs_file* file = Open_Document(path, layer, &exists);
                if (file != nullptr) vfs::fclose(file);
                if (!exists) {
                    if (required) {
                        diagnostic->location.source = path;
                        diagnostic->message = "selected startup configuration not found";
                    }
                    return !required;
                }
                s_cfg_document part;
                if (!Load_Document_From(path, &part, diagnostic, layer)) return false;
                for (auto& statement : part.statements) {
                    document->statements.push_back(std::move(statement));
                }
                found_any = true;
                return true;
            };
            const bool user_entry = strcasecmp(entry_path.c_str(), "user.cfg") == 0;
            const auto entry_layer = strcasecmp(entry_path.c_str(), "orion2re.cfg") == 0 ? DOCUMENT_DATA : DOCUMENT_VFS;
            if ((!user_entry && !append(entry_path, entry_layer, require_entry)) ||
                !append("user.cfg", DOCUMENT_DATA, false) || !append("user.cfg", DOCUMENT_WRITABLE, false)) return false;
            if (user_entry && require_entry && !found_any) {
                diagnostic->location.source = entry_path;
                diagnostic->message = "selected startup configuration not found";
                return false;
            }
            if (loaded != nullptr) *loaded = found_any;
            return true;
        }

        bool Config_Group_Changed(t_config_group group,
            const s_config_state& prior,
            const s_config_state& current) {
            if (prior.values.Shares_Baseline(current.values)) {
                const auto unchanged = [&](size_t index, const s_typed_value&) {
                    const auto id = static_cast<t_variable_id>(index);
                    return Get_Variable_Group(id) != group || Config_Values_Equal(prior.values[id], current.values[id]);
                };
                return !prior.values.Visit_Stored(unchanged) || !current.values.Visit_Stored(unchanged);
            }
            for (t_variable_id variable_id = 0;
                 variable_id < variable_count;
                 ++variable_id) {
                if (Get_Variable_Group(variable_id) == group &&
                    !Config_Values_Equal(prior.values[variable_id],
                        current.values[variable_id])) {
                    return true;
                }
            }
            return false;
        }

        bool Reload_All_Config_Groups(
            const s_config_group_descriptor* descriptor, bool) {
            return descriptor != nullptr;
        }

    } // namespace

    bool Load_Config_File(game::s_game& owner, const char* entry_path, const char* package_id, s_effective_config* effective, s_cfg_diagnostic* diagnostic) {
        if (entry_path == nullptr || package_id == nullptr ||
            effective == nullptr || diagnostic == nullptr) {
            return false;
        }
        *diagnostic = {};
        std::string normalized_entry;
        if (!Canonicalize_Path(entry_path, &normalized_entry)) {
            diagnostic->location.source = entry_path;
            diagnostic->message = "invalid configuration entry path";
            return false;
        }

        s_cfg_document document;
        if (!Load_Document(normalized_entry, &document, diagnostic)) {
            return false;
        }
        return Apply_Config_With_Mods(owner, document, package_id, effective, diagnostic, Load_Document);
    }

    bool Load_Startup_Config(game::s_game& owner, const char* entry_path, const char* package_id, s_effective_config* effective, bool* loaded, s_cfg_diagnostic* diagnostic, bool require_file) {
        s_config_profile profile("startup");
        if (entry_path == nullptr || package_id == nullptr || effective == nullptr ||
            loaded == nullptr || diagnostic == nullptr) {
            return false;
        }
        *loaded = false;
        *diagnostic = {};
        std::string normalized_entry;
        if (!Canonicalize_Path(entry_path, &normalized_entry)) {
            diagnostic->location.source = entry_path;
            diagnostic->message = "invalid configuration entry path";
            return false;
        }
        if (!Initialize_Effective_Config(effective)) {
            diagnostic->message = "unable to initialize configuration defaults";
            return false;
        }
        s_cfg_document document;
        bool found_files = false;
        if (!Load_Startup_Document(normalized_entry, &document, diagnostic, require_file, &found_files)) return false;
        auto& ruleset = game::Ensure_Game_Runtime(owner).ruleset;
        auto& active_config = ruleset.config;
        if (!found_files) {
            if (!Commit_Initial_State(&effective->state)) {
                diagnostic->message = "unable to commit configuration defaults";
                return false;
            }
            internal::Reset_Loaded_Mods();
            active_config = {};
            active_config.baseline.effective = *effective;
            active_config.entry_path = normalized_entry;
            active_config.base_package = package_id;
            ruleset.ready = true;
            ruleset.launch_config = active_config;
            ruleset.launch_document = {};
            ruleset.loaded_game_config = false;
            ruleset.Invalidate_Caches();
            return true;
        }
        std::vector<std::string> package_order;
        std::vector<s_mod_requirement> required_mods;
        if (!Apply_Config_With_Mods(owner, document, package_id, effective, diagnostic, Load_Document, &package_order, nullptr, nullptr, nullptr, nullptr, &required_mods)) {
            return false;
        }
        active_config = {};
        active_config.baseline.effective = *effective;
        active_config.entry_path = normalized_entry;
        active_config.base_package = package_id;
        active_config.package_order = std::move(package_order);
        active_config.required_mods = std::move(required_mods);
        ruleset.launch_config = active_config;
        ruleset.launch_document = document;
        ruleset.loaded_game_config = false;
        ruleset.ready = true;
        ruleset.Invalidate_Caches();
        *loaded = true;
        return true;
    }

    bool Commit_Active_Config_Writes(game::s_game& owner, const s_config_write_set* writes,
        s_cfg_diagnostic* diagnostic) {
        if (writes == nullptr || diagnostic == nullptr || !owner.runtime || !owner.runtime->ruleset.ready) {
            return false;
        }
        auto& ruleset = owner.runtime->ruleset;
        auto& active_config = ruleset.config;
        *diagnostic = {};
        s_active_config candidate = active_config;
        for (const s_config_write& write : writes->writes) {
            s_prior_value prior;
            prior.leaf_index = write.leaf_index;
            if (!Read_State_Leaf_Value(&candidate.baseline.effective.state,
                    write.variable_id,
                    write.leaf_index,
                    &prior.value)) {
                diagnostic->message =
                    "unable to record active configuration override history";
                return false;
            }
            prior.provenance =
                candidate.baseline.effective.provenance.Read(write.variable_id);
            s_config_write_set single_write;
            single_write.writes.push_back(write);
            if (!Apply_Write_Set(&single_write,
                    &candidate.baseline.effective.state,
                    diagnostic)) {
                if (diagnostic->message.empty()) {
                    diagnostic->message =
                        "unable to commit active configuration overrides";
                }
                return false;
            }
            candidate.baseline.effective.prior_values[write.variable_id].push_back(std::move(prior));
            candidate.baseline.effective.provenance[write.variable_id].has_override = true;
            candidate.baseline.effective.provenance[write.variable_id].package_id =
                write.package_id.empty() ? "command_line" : write.package_id;
            candidate.baseline.effective.provenance[write.variable_id].location = write.provenance;
        }
        static_assert(CONFIG_GROUP_COUNT <= 32);
        const uint32_t group_mask = CONFIG_GROUP_COUNT == 32
            ? UINT32_MAX
            : (UINT32_C(1) << CONFIG_GROUP_COUNT) - 1;
        if (!Validate_Effective_Config(&candidate.baseline.effective, diagnostic) ||
            !Commit_Config_Transition(group_mask,
                &active_config.baseline.effective.state,
                &candidate.baseline.effective.state)) {
            if (diagnostic->message.empty()) {
                diagnostic->message = "unable to commit active configuration overrides";
            }
            return false;
        }
        active_config = std::move(candidate);
        if (!ruleset.loaded_game_config) ruleset.launch_config = active_config;
        ruleset.Invalidate_Caches();
        CONFIG_REFRESH::Refresh_After_Config_Reload(owner);
        return true;
    }

    bool Record_Active_Native_Config_Write(game::s_game& owner, t_variable_id variable_id) {
        return owner.runtime && Record_Active_Native_Config_Write(owner.runtime->ruleset, variable_id);
    }

    bool Record_Active_Native_Config_Write(game::s_ruleset_context& ruleset, t_variable_id variable_id) {
        if (!ruleset.ready || variable_id >= variable_count) return false;
        s_typed_value value;
        if (!generated::Get_Current_Value(variable_id, &value) ||
            !Set_State_Value(
                &ruleset.config.baseline.effective.state, variable_id, value)) {
            return false;
        }
        ruleset.Invalidate_Caches();
        return true;
    }

    bool Restore_Active_Config(game::s_game& owner, const s_active_config* snapshot,
        s_cfg_diagnostic* diagnostic) {
        if (snapshot == nullptr || diagnostic == nullptr || !owner.runtime || !owner.runtime->ruleset.ready ||
            snapshot->baseline.effective.state.values.size() != variable_count ||
            snapshot->baseline.effective.provenance.size() != variable_count ||
            snapshot->baseline.effective.prior_values.size() != variable_count) {
            return false;
        }
        *diagnostic = {};
        auto& ruleset = owner.runtime->ruleset;
        auto& active_config = ruleset.config;
        static_assert(CONFIG_GROUP_COUNT <= 32);
        const uint32_t group_mask = CONFIG_GROUP_COUNT == 32
            ? UINT32_MAX
            : (UINT32_C(1) << CONFIG_GROUP_COUNT) - 1;
        if (!Commit_Config_Transition(group_mask,
                &active_config.baseline.effective.state,
                &snapshot->baseline.effective.state)) {
            diagnostic->message = "unable to restore active configuration";
            return false;
        }
        active_config = *snapshot;
        ruleset.Invalidate_Caches();
        CONFIG_REFRESH::Refresh_After_Config_Reload(owner);
        return true;
    }

    const s_active_config* Get_Active_Config(const game::s_game& owner) {
        return owner.runtime && owner.runtime->ruleset.ready ? &owner.runtime->ruleset.config : nullptr;
    }

    bool Restore_Launch_Config(game::s_game& owner, s_cfg_diagnostic* diagnostic) {
        if (diagnostic == nullptr) return false;
        *diagnostic = {};
        if (!owner.runtime || !owner.runtime->ruleset.ready || !owner.runtime->ruleset.loaded_game_config) return true;
        auto& ruleset = owner.runtime->ruleset;
        auto& active_config = ruleset.config;
        const auto& launch_config = ruleset.launch_config;
        s_effective_config restored;
        std::vector<std::string> order;
        std::vector<s_mod_requirement> requirements;
        if (!Apply_Config_With_Mods(owner, ruleset.launch_document, launch_config.base_package.c_str(),
                &restored, diagnostic, Load_Document, &order, nullptr,
                &launch_config.required_mods, nullptr, nullptr, &requirements, nullptr,
                &active_config.baseline.effective.state, &launch_config.baseline.effective)) return false;
        active_config = launch_config;
        active_config.baseline.effective = std::move(restored);
        active_config.package_order = std::move(order);
        active_config.required_mods = std::move(requirements);
        ruleset.loaded_game_config = false;
        ruleset.Invalidate_Caches();
        return true;
    }

    void Shutdown_Config_Loader(game::s_game& owner) {
        document_cache.clear();
        if (owner.runtime) {
            auto& ruleset = owner.runtime->ruleset;
            ruleset.launch_config = {};
            ruleset.launch_document = {};
            ruleset.loaded_game_config = false;
            ruleset.config = {};
            ruleset.ready = false;
            ruleset.Invalidate_Caches();
        }
        internal::Reset_Loaded_Mods();
    }

    bool Get_Prepared_Active_Config_Snapshot(const game::s_game& owner,
        const s_config_snapshot_descriptor* descriptor,
        const s_prepared_config_snapshot** snapshot,
        s_cfg_diagnostic* diagnostic) {
        return owner.runtime && Get_Prepared_Config_Snapshot(owner.runtime->ruleset, descriptor, snapshot, diagnostic);
    }

    bool Get_Prepared_Config_Snapshot(const game::s_ruleset_context& ruleset,
        const s_config_snapshot_descriptor* descriptor,
        const s_prepared_config_snapshot** snapshot, s_cfg_diagnostic* diagnostic) {
        if (!ruleset.ready || descriptor == nullptr ||
            snapshot == nullptr || diagnostic == nullptr) {
            return false;
        }
        *diagnostic = {};
        s_prepared_config_snapshot* cache = nullptr;
        if (descriptor == &saved_config_snapshot) {
            cache = &ruleset.save_cache;
        } else if (descriptor == &synchronized_config_snapshot) {
            cache = &ruleset.sync_cache;
        } else {
            diagnostic->message =
                "configuration snapshot descriptor is not cacheable";
            return false;
        }
        if (cache->bytes.empty() &&
            !Prepare_Config_Snapshot(descriptor,
                &ruleset.config.baseline.effective.state,
                &ruleset.config.required_mods,
                cache)) {
            diagnostic->message = "unable to prepare active configuration snapshot";
            return false;
        }
        *snapshot = cache;
        return true;
    }

    bool Get_Canonical_Active_Config_Identity(const game::s_game& owner,
        const std::vector<uint8_t>** identity,
        s_cfg_diagnostic* diagnostic) {
        return owner.runtime && Get_Canonical_Config_Identity(owner.runtime->ruleset, identity, diagnostic);
    }

    bool Get_Canonical_Config_Identity(const game::s_ruleset_context& ruleset,
        const std::vector<uint8_t>** identity, s_cfg_diagnostic* diagnostic) {
        if (!ruleset.ready || identity == nullptr ||
            diagnostic == nullptr) {
            return false;
        }
        *diagnostic = {};
        if (ruleset.identity_cache.empty()) {
            std::string identity_diagnostic;
            if (!Build_Sparse_Config_Identity(
                    &synchronized_config_snapshot,
                    &ruleset.config.baseline.effective.state,
                    &ruleset.identity_cache,
                    &identity_diagnostic)) {
                diagnostic->message = identity_diagnostic.empty()
                    ? "unable to build active configuration identity"
                    : identity_diagnostic;
                return false;
            }
        }
        *identity = &ruleset.identity_cache;
        return true;
    }

    bool Commit_Config_Snapshot(game::s_game& owner, const s_config_snapshot_descriptor* descriptor,
        const s_config_state* state,
        s_cfg_diagnostic* diagnostic) {
        if (descriptor == nullptr || state == nullptr || diagnostic == nullptr ||
            descriptor->variables == nullptr || descriptor->variable_count == 0 ||
            state->values.size() != variable_count) {
            return false;
        }
        *diagnostic = {};
        for (uint32_t index = 0;
             descriptor != &saved_config_snapshot && descriptor != &synchronized_config_snapshot && index < descriptor->variable_count;
             ++index) {
            const t_variable_id variable_id = descriptor->variables[index];
            if (variable_id >= variable_count ||
                (descriptor->group_mask &
                    (UINT32_C(1) << Get_Variable_Group(variable_id))) == 0) {
                diagnostic->message = "invalid configuration snapshot descriptor";
                return false;
            }
        }
        if (!owner.runtime || !owner.runtime->ruleset.ready) {
            if (!Commit_Config_Groups(descriptor->group_mask, state)) {
                diagnostic->message = "unable to commit configuration snapshot";
                return false;
            }
        } else {
            auto& ruleset = owner.runtime->ruleset;
            auto& active_config = ruleset.config;
            s_active_config merged = active_config;
            if (!Overlay_Config_State(descriptor,
                    state,
                    &merged.baseline.effective.state)) {
                diagnostic->message = "invalid configuration snapshot state";
                return false;
            }
            const auto included = [&](size_t id) {
                return Snapshot_Contains_Variable(descriptor, static_cast<t_variable_id>(id));
            };
            merged.baseline.effective.provenance.Erase_Stored_If(included);
            merged.baseline.effective.prior_values.Erase_Stored_If(included);
            if (!Commit_Config_Transition(descriptor->group_mask,
                    &active_config.baseline.effective.state,
                    &merged.baseline.effective.state)) {
                diagnostic->message = "unable to commit configuration snapshot";
                return false;
            }
            active_config = std::move(merged);
            ruleset.loaded_game_config = true;
            ruleset.Invalidate_Caches();
        }

        bool refreshed_groups[CONFIG_GROUP_COUNT] = {};
        for (int group_index = 0; group_index < CONFIG_GROUP_COUNT; ++group_index) {
            refreshed_groups[group_index] =
                (descriptor->group_mask & (UINT32_C(1) << group_index)) != 0;
        }
        CONFIG_REFRESH::Refresh_After_Config_Reload(owner, refreshed_groups);
        return true;
    }

    bool Reapply_Config_Snapshot(game::s_game& owner, const std::vector<s_mod_requirement>& required_mods,
        const s_config_snapshot_descriptor* descriptor,
        const s_config_state* state,
        s_cfg_diagnostic* diagnostic,
        const orion2re::lua::s_lua_save_snapshot* lua_snapshot,
        t_lua_save_stager stage_lua_save) {
        s_config_profile profile("restore-snapshot");
        if (descriptor == nullptr || state == nullptr || diagnostic == nullptr) {
            return false;
        }
        *diagnostic = {};
        if (!owner.runtime || !owner.runtime->ruleset.ready) {
            diagnostic->message = "active configuration is not initialized";
            return false;
        }
        auto& ruleset = owner.runtime->ruleset;
        auto& active_config = ruleset.config;
        constexpr char HASH_MISMATCH_SETTING[] =
            "interface.allow_lua_source_hash_mismatch";
        t_variable_id hash_mismatch_id = CONFIG_NO_VARIABLE;
        const bool preserve_hash_mismatch_override =
            Find_Variable(HASH_MISMATCH_SETTING,
                sizeof(HASH_MISMATCH_SETTING) - 1,
                &hash_mismatch_id) &&
            active_config.baseline.effective.provenance.Read(hash_mismatch_id).has_override;
        s_typed_value hash_mismatch_value;
        s_value_provenance hash_mismatch_provenance;
        std::vector<s_prior_value> hash_mismatch_prior_values;
        if (preserve_hash_mismatch_override) {
            hash_mismatch_value =
                active_config.baseline.effective.state.values.Read(hash_mismatch_id);
            hash_mismatch_provenance =
                active_config.baseline.effective.provenance.Read(hash_mismatch_id);
            hash_mismatch_prior_values =
                active_config.baseline.effective.prior_values.Read(hash_mismatch_id);
        }

        s_cfg_document document;
        if (!Load_Startup_Document(active_config.entry_path, &document, diagnostic)) {
            return false;
        }

        s_effective_config effective;
        std::vector<std::string> package_order;
        std::vector<s_mod_requirement> resolved_packages;
        if (!Apply_Config_With_Mods(owner,
                document, active_config.base_package.c_str(), &effective, diagnostic, Load_Document, &package_order, nullptr, &required_mods, descriptor, state, &resolved_packages, lua_snapshot, &active_config.baseline.effective.state, nullptr, stage_lua_save)) {
            return false;
        }
        if (preserve_hash_mismatch_override) {
            if (!Set_State_Value(&effective.state,
                    hash_mismatch_id,
                    hash_mismatch_value)) {
                diagnostic->message =
                    "unable to preserve Lua source hash override";
                return false;
            }
            effective.provenance[hash_mismatch_id] =
                std::move(hash_mismatch_provenance);
            effective.prior_values[hash_mismatch_id] =
                std::move(hash_mismatch_prior_values);
            orion2re::lua::allow_source_hash_mismatch =
                hash_mismatch_value.bool_value;
        }

        active_config.baseline.effective = std::move(effective);
        active_config.package_order = std::move(package_order);
        active_config.required_mods = std::move(resolved_packages);
        ruleset.loaded_game_config = true;
        ruleset.Invalidate_Caches();
        return true;
    }

    bool Stage_Network_Config_Snapshot(game::s_game& owner, const void* bytes,
        uint32_t size,
        s_network_config_candidate** candidate,
        s_cfg_diagnostic* diagnostic) {
        if (bytes == nullptr || size == 0 || candidate == nullptr ||
            diagnostic == nullptr) {
            return false;
        }
        *candidate = nullptr;
        *diagnostic = {};
        const auto* active_config = Get_Active_Config(owner);
        if (!active_config) {
            diagnostic->message = "active configuration is not initialized";
            return false;
        }
        SERIAL::Reader_ reader(bytes, size, "invalid network configuration snapshot");
        s_config_snapshot snapshot;
        if (!Read_Config_Snapshot(
                &reader, &synchronized_config_snapshot, &snapshot, &diagnostic->message)) {
            return false;
        }
        if (reader.Remaining() != 0) {
            diagnostic->message = "The host's game configuration contains unexpected extra data.";
            return false;
        }
        if (!snapshot.has_required_mods) {
            diagnostic->message = "The host's game configuration is missing its required mod list.";
            return false;
        }
        s_cfg_document document;
        if (!Load_Startup_Document(active_config->entry_path, &document, diagnostic)) {
            return false;
        }
        auto* staged = new (std::nothrow) s_network_config_candidate;
        if (staged == nullptr) {
            diagnostic->message = "unable to allocate network configuration";
            return false;
        }
        if (!Stage_Config_With_Mods_Transaction(owner.world, document,
                active_config->base_package.c_str(),
                diagnostic,
                Load_Document,
                &snapshot.required_mods,
                &synchronized_config_snapshot,
                &snapshot.state,
                &staged->transaction)) {
            delete staged;
            return false;
        }
        *candidate = staged;
        return true;
    }

    const orion2re::lua::s_lua_registry* Get_Network_Config_Candidate_Registry(
        const s_network_config_candidate* candidate) {
        return candidate == nullptr
            ? nullptr
            : Get_Staged_Config_Registry(candidate->transaction);
    }

    bool Finalize_Network_Config_Snapshot(game::s_game& owner,
        s_network_config_candidate** candidate,
        const void* lua_snapshot,
        uint32_t lua_snapshot_size,
        std::string* diagnostic, ::game::s_game_state* world) {
        if (candidate == nullptr || *candidate == nullptr ||
            lua_snapshot == nullptr ||
            lua_snapshot_size == 0 || diagnostic == nullptr || !owner.runtime || !owner.runtime->ruleset.ready) {
            return false;
        }
        auto& ruleset = owner.runtime->ruleset;
        auto& active_config = ruleset.config;
        SERIAL::Reader_ reader(lua_snapshot,
            lua_snapshot_size,
            "invalid network Lua save snapshot");
        orion2re::lua::s_lua_save_snapshot snapshot;
        if (!orion2re::lua::Read_Lua_Save_Snapshot(
                &reader, (world ? *world : owner.world).ship_slots.size(), &snapshot, diagnostic) ||
            reader.Remaining() != 0 ||
            !Restore_Lua_Save_To_Config_Transaction(owner,
                (*candidate)->transaction, &snapshot,
                &active_config.baseline.effective.state, diagnostic, world)) {
            return false;
        }
        s_cfg_diagnostic config_diagnostic;
        if (!Commit_Config_With_Mods_Transaction(owner,
                &(*candidate)->transaction,
                &active_config.baseline.effective,
                &active_config.package_order,
                &active_config.required_mods,
                &config_diagnostic, world)) {
            *diagnostic = config_diagnostic.message;
            return false;
        }
        ruleset.Invalidate_Caches();
        delete *candidate;
        ruleset.loaded_game_config = true;
        *candidate = nullptr;
        return true;
    }

    bool Commit_Network_Config_Snapshot(game::s_game& owner,
        s_network_config_candidate** candidate,
        s_cfg_diagnostic* diagnostic) {
        if (candidate == nullptr || *candidate == nullptr ||
            diagnostic == nullptr || !owner.runtime) {
            return false;
        }
        auto& ruleset = owner.runtime->ruleset;
        auto& active_config = ruleset.config;
        s_network_config_candidate* staged = *candidate;
        if (!Commit_Config_With_Mods_Transaction(owner, &staged->transaction,
                &active_config.baseline.effective,
                &active_config.package_order,
                &active_config.required_mods,
                diagnostic)) {
            return false;
        }
        ruleset.Invalidate_Caches();
        delete staged;
        ruleset.loaded_game_config = true;
        *candidate = nullptr;
        return true;
    }

    void Discard_Network_Config_Snapshot(
        s_network_config_candidate** candidate) {
        if (candidate == nullptr || *candidate == nullptr) {
            return;
        }
        s_network_config_candidate* staged = *candidate;
        Discard_Config_With_Mods_Transaction(&staged->transaction);
        delete staged;
        *candidate = nullptr;
    }

    bool Reconstruct_Active_Lua_Runtimes(game::s_game& owner, std::string* diagnostic) {
        if (diagnostic == nullptr) {
            return false;
        }
        diagnostic->clear();
        if (!owner.runtime || !owner.runtime->ruleset.ready) {
            *diagnostic = "active configuration is not initialized";
            return false;
        }
        const auto& ruleset_config = owner.runtime->ruleset.config;
        orion2re::lua::s_lua_save_snapshot snapshot;
        if (!orion2re::lua::Capture_Lua_Save_Snapshot(
                owner, &snapshot, diagnostic)) {
            return false;
        }
        s_cfg_document document;
        s_cfg_diagnostic config_diagnostic;
        if (!Load_Startup_Document(
                ruleset_config.entry_path, &document, &config_diagnostic)) {
            *diagnostic = config_diagnostic.message;
            return false;
        }
        const s_effective_config prior = ruleset_config.baseline.effective;
        // Recorded native writes invalidate the loader identity cache, not the
        // active Lua registry. Compare against the current authoritative values.
        if (!orion2re::lua::Finalize_Registry_Fingerprint(
                &snapshot.registry, &prior.state, diagnostic)) return false;
        s_config_with_mods_transaction* transaction = nullptr;
        if (!Stage_Config_With_Mods_Transaction(owner.world, document,
                ruleset_config.base_package.c_str(),
                &config_diagnostic,
                Load_Document,
                &ruleset_config.required_mods,
                nullptr,
                nullptr,
                &transaction,
                &prior)) {
            *diagnostic = config_diagnostic.message;
            return false;
        }
        if (!orion2re::lua::Compare_Registry_Fingerprints(
                &snapshot.registry,
                Get_Staged_Config_Registry(transaction),
                diagnostic)) {
            Discard_Config_With_Mods_Transaction(&transaction);
            return false;
        }
        if (!Restore_Lua_Save_To_Config_Transaction(owner,
                transaction, &snapshot, &prior.state, diagnostic)) {
            Discard_Config_With_Mods_Transaction(&transaction);
            return false;
        }
        if (!Commit_Reconstructed_Lua_Runtimes_Transaction(owner,
                &transaction, &config_diagnostic)) {
            *diagnostic = config_diagnostic.message;
            Discard_Config_With_Mods_Transaction(&transaction);
            return false;
        }
        return true;
    }

    bool Can_Reload_Config_Group(const s_config_group_descriptor* descriptor,
        bool network_game) {
        return descriptor != nullptr && !descriptor->save &&
            (!network_game || !descriptor->synchronize);
    }

    bool Reload_Active_Config_Groups(game::s_game& owner, bool network_game,
        s_cfg_diagnostic* diagnostic,
        t_config_group_merger merge_group,
        t_config_group_reload_policy reload_policy) {
        if (diagnostic == nullptr) return false;
        *diagnostic = {};
        if (!owner.runtime || !owner.runtime->ruleset.ready) {
            diagnostic->message = "active configuration is not initialized";
            return false;
        }
        auto& ruleset = owner.runtime->ruleset;
        auto& active_config = ruleset.config;
        s_cfg_document document;
        if (!Load_Startup_Document(active_config.entry_path, &document, diagnostic)) {
            return false;
        }
        s_effective_config candidate;
        if (!Stage_Config_With_Active_Mods(
                document, active_config.base_package.c_str(), &candidate, diagnostic, Load_Document)) {
            return false;
        }
        if (merge_group == nullptr) merge_group = Merge_Config_Group;
        if (reload_policy == nullptr) reload_policy = Can_Reload_Config_Group;
        s_effective_config merged = active_config.baseline.effective;
        bool reloaded_groups[CONFIG_GROUP_COUNT] = {};
        for (int group_index = 0; group_index < CONFIG_GROUP_COUNT; ++group_index) {
            const t_config_group group = (t_config_group)group_index;
            const s_config_group_descriptor* descriptor = Get_Config_Group(group);
            if (!reload_policy(descriptor, network_game)) {
                continue;
            }
            if (!merge_group(group, &candidate, &merged)) {
                diagnostic->message = "unable to commit configuration group";
                return false;
            }
            reloaded_groups[group] = true;
        }
        uint32_t reloaded_group_mask = 0;
        for (int group_index = 0; group_index < CONFIG_GROUP_COUNT; ++group_index) {
            if (reloaded_groups[group_index]) {
                reloaded_group_mask |= UINT32_C(1) << group_index;
            }
        }
        if (!Commit_Config_Transition(reloaded_group_mask,
                &active_config.baseline.effective.state,
                &merged.state)) {
            diagnostic->message = "unable to commit configuration state";
            return false;
        }
        std::vector<std::string> changed_groups;
        for (int group_index = 0;
             group_index < CONFIG_GROUP_COUNT;
             ++group_index) {
            if (!reloaded_groups[group_index]) {
                continue;
            }
            const t_config_group group =
                static_cast<t_config_group>(group_index);
            if (Config_Group_Changed(group,
                    active_config.baseline.effective.state,
                    merged.state)) {
                changed_groups.push_back(Get_Config_Group(group)->id);
            }
        }
        active_config.baseline.effective = std::move(merged);
        ruleset.Invalidate_Caches();
        CONFIG_REFRESH::Refresh_After_Config_Reload(owner, reloaded_groups);
        if (!network_game) {
            std::string lua_diagnostic;
            if (!orion2re::lua::Dispatch_Active_Configuration_Reloaded_Event(owner,
                    &changed_groups, &lua_diagnostic)) {
                diagnostic->message = lua_diagnostic;
                return false;
            }
        }
        return true;
    }

    bool Reload_All_Active_Config_Groups(game::s_game& owner, s_cfg_diagnostic* diagnostic) {
        return Reload_Active_Config_Groups(
            owner, false, diagnostic, nullptr, Reload_All_Config_Groups);
    }

} // namespace config