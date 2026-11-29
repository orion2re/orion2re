#include "lua/lua_registry.h"

#include <algorithm>

#include "config/semantic_version.h"

namespace orion2re::lua {
    namespace {

        std::vector<s_lua_runtime_source_record> Source_Inventory_(
            const s_lua_registry* registry) {
            std::vector<s_lua_runtime_source_record> result;
            for (const s_lua_runtime_package_record& package :
                registry->runtime_packages) {
                result.insert(result.end(), package.sources.begin(), package.sources.end());
            }
            std::sort(result.begin(), result.end(), [](const s_lua_runtime_source_record& left, const s_lua_runtime_source_record& right) {
                return left.path != right.path
                    ? left.path < right.path
                    : left.source_hash < right.source_hash;
            });
            result.erase(std::unique(result.begin(), result.end(), [](const s_lua_runtime_source_record& left, const s_lua_runtime_source_record& right) {
                return left.path == right.path &&
                    left.source_hash == right.source_hash;
            }),
                result.end());
            return result;
        }

        std::string Package_Version_(const s_lua_registry* registry,
            const std::string& package_id) {
            for (const s_lua_package_record& package :
                registry->packages_high_to_low_priority) {
                if (package.id == package_id) return package.version;
            }
            for (const s_lua_runtime_package_record& package :
                registry->runtime_packages) {
                if (package.package_id == package_id) {
                    return package.package_version;
                }
            }
            return {};
        }

        std::vector<s_lua_runtime_source_record> Package_Sources_(
            const s_lua_registry* registry, const std::string& package_id) {
            std::vector<s_lua_runtime_source_record> result;
            for (const s_lua_runtime_package_record& package :
                registry->runtime_packages) {
                if (package.package_id == package_id) {
                    result.insert(
                        result.end(), package.sources.begin(), package.sources.end());
                    for (const s_lua_runtime_migration_record& migration :
                        package.migrations) {
                        result.push_back({migration.path, migration.source_hash});
                    }
                }
            }
            std::sort(result.begin(), result.end(), [](const s_lua_runtime_source_record& left, const s_lua_runtime_source_record& right) {
                return left.path != right.path
                    ? left.path < right.path
                    : left.source_hash < right.source_hash;
            });
            result.erase(std::unique(result.begin(), result.end(), [](const s_lua_runtime_source_record& left, const s_lua_runtime_source_record& right) {
                return left.path == right.path &&
                    left.source_hash == right.source_hash;
            }),
                result.end());
            return result;
        }

        std::vector<std::string> Source_Package_Ids_(
            const s_lua_registry* registry) {
            std::vector<std::string> result;
            for (const s_lua_runtime_package_record& package :
                registry->runtime_packages) {
                result.push_back(package.package_id);
            }
            std::sort(result.begin(), result.end());
            result.erase(std::unique(result.begin(), result.end()), result.end());
            return result;
        }

        std::string Quoted_(const std::string& value) {
            return "'" + value + "'";
        }

        bool Mismatch_(std::string* diagnostic, const std::string& message) {
            *diagnostic = message;
            return false;
        }

        std::string Mod_List_(const std::vector<std::string>& ids) {
            std::string result;
            for (const auto& id : ids) {
                if (!result.empty()) result += ", ";
                result += Quoted_(id);
            }
            return result.empty() ? "(none)" : result;
        }

        std::string Package_List_Mismatch_(const s_lua_registry* expected,
            const s_lua_registry* actual) {
            std::vector<std::string> required, loaded;
            for (const auto& package : expected->packages_high_to_low_priority) required.push_back(package.id);
            for (const auto& package : actual->packages_high_to_low_priority) loaded.push_back(package.id);
            auto sorted_required = required;
            auto sorted_loaded = loaded;
            std::sort(sorted_required.begin(), sorted_required.end());
            std::sort(sorted_loaded.begin(), sorted_loaded.end());
            if (sorted_required == sorted_loaded) {
                return "Mod priority differs from the required configuration.\nRequired priority (highest first): " +
                    Mod_List_(required) + ".\nLoaded priority (highest first): " + Mod_List_(loaded) + ".";
            }
            return "The required and loaded mod lists differ.\nRequired mods: " + Mod_List_(required) +
                ".\nLoaded mods: " + Mod_List_(loaded) + ".";
        }

        std::string Runtime_Package_Mismatch_(const s_lua_runtime_package_record& left,
            const s_lua_runtime_package_record& right) {
            const std::string prefix = "Mod " + Quoted_(left.package_id);
            const auto versions = [](uint32_t required, uint32_t loaded) {
                return "\nRequired: " + std::to_string(required) + ".\nLoaded: " + std::to_string(loaded) + ".";
            };
            if (left.package_id != right.package_id) {
                return "The mods providing saved script data differ.\nRequired mod: " + Quoted_(left.package_id) +
                    ".\nLoaded mod: " + Quoted_(right.package_id) + ".";
            }
            if (left.api != right.api) return prefix + " uses a different scripting API." + versions(left.api, right.api);
            if (left.services.size() != right.services.size()) {
                return prefix + " provides a different set of scripting services.\nRequired services: " +
                    std::to_string(left.services.size()) + ".\nLoaded services: " + std::to_string(right.services.size()) + ".";
            }
            for (size_t index = 0; index < left.services.size(); ++index) {
                if (left.services[index].name != right.services[index].name) {
                    return prefix + " provides a different scripting service.\nRequired service: " +
                        Quoted_(left.services[index].name) + ".\nLoaded service: " + Quoted_(right.services[index].name) + ".";
                }
                if (left.services[index].version != right.services[index].version) {
                    return prefix + " provides a different version of scripting service " + Quoted_(left.services[index].name) +
                        "." + versions(left.services[index].version, right.services[index].version);
                }
            }
            if (left.storage_version != right.storage_version) {
                return prefix + " uses a different save-data format." + versions(left.storage_version, right.storage_version);
            }
            if (left.migrations.size() != right.migrations.size()) return prefix + " has different save-data upgrade steps.";
            for (size_t index = 0; index < left.migrations.size(); ++index) {
                const auto& a = left.migrations[index];
                const auto& b = right.migrations[index];
                if (a.from != b.from || a.to != b.to || a.path != b.path) return prefix + " has different save-data upgrade steps.";
            }
            if (!config::Semantic_Versions_Equal(left.package_version, right.package_version)) {
                return prefix + " version differs.\nRequired version: " + left.package_version +
                    ".\nLoaded version: " + right.package_version + ".";
            }
            return prefix + " registers different script callbacks from the required configuration.";
        }

        std::string Script_Set_Mismatch_(const std::string& id, size_t required, size_t loaded) {
            return "Mod " + Quoted_(id) + " loads a different set of scripts.\nRequired script count: " +
                std::to_string(required) + ".\nLoaded script count: " + std::to_string(loaded) + ".";
        }

        std::string Script_Content_Mismatch_(const std::string& id) {
            return "Scripts in mod " + Quoted_(id) +
                " differ from the required configuration. Use the matching mod files.";
        }

        std::string Registry_Script_Mismatch_(const s_lua_registry* expected,
            const s_lua_registry* actual) {
            for (size_t index = 0; index < expected->runtime_packages.size(); ++index) {
                const auto& left = expected->runtime_packages[index];
                const auto& right = actual->runtime_packages[index];
                if (left.sources.size() != right.sources.size()) {
                    return Script_Set_Mismatch_(left.package_id, left.sources.size(), right.sources.size());
                }
                for (size_t source = 0; source < left.sources.size(); ++source) {
                    if (left.sources[source].path != right.sources[source].path) {
                        return Script_Set_Mismatch_(left.package_id, left.sources.size(), right.sources.size());
                    }
                    if (left.sources[source].source_hash != right.sources[source].source_hash) {
                        return Script_Content_Mismatch_(left.package_id);
                    }
                }
            }
            return "The loaded mod scripts differ from the required configuration.";
        }

        bool Compare_Runtime_Versions_(const s_lua_registry* expected,
            const s_lua_registry* actual,
            std::string* diagnostic) {
            if (expected->fingerprint_version != actual->fingerprint_version) {
                return Mismatch_(diagnostic, "The mod compatibility format is not supported.\nRequired format: " + std::to_string(expected->fingerprint_version) + ".\nThis game uses: " + std::to_string(actual->fingerprint_version) + ". Use a compatible game version.");
            }
            if (expected->lua_version != actual->lua_version) {
                return Mismatch_(diagnostic, "The scripting engine version differs.\nRequired version: " + expected->lua_version + ".\nThis game uses: " + actual->lua_version + ". Use a compatible game version.");
            }
            if (expected->profile_version != actual->profile_version) {
                return Mismatch_(diagnostic, "The scripting compatibility profile differs.\nRequired profile: " + std::to_string(expected->profile_version) + ".\nThis game uses: " + std::to_string(actual->profile_version) + ". Use a compatible game version.");
            }
            return true;
        }

        bool Equal_Runtime_Package_(const s_lua_runtime_package_record& left,
            const s_lua_runtime_package_record& right) {
            if (left.package_id != right.package_id ||
                !config::Semantic_Versions_Equal(
                    left.package_version, right.package_version) ||
                left.api != right.api ||
                left.storage_version != right.storage_version ||
                left.migrations.size() != right.migrations.size() ||
                left.services.size() != right.services.size() ||
                left.callbacks.size() != right.callbacks.size()) {
                return false;
            }
            for (size_t index = 0; index < left.migrations.size(); ++index) {
                const s_lua_runtime_migration_record& a = left.migrations[index];
                const s_lua_runtime_migration_record& b = right.migrations[index];
                if (a.from != b.from || a.to != b.to || a.path != b.path) {
                    return false;
                }
            }
            for (size_t index = 0; index < left.services.size(); ++index) {
                if (left.services[index].name != right.services[index].name ||
                    left.services[index].version != right.services[index].version) {
                    return false;
                }
            }
            for (size_t index = 0; index < left.callbacks.size(); ++index) {
                const s_lua_runtime_callback_record& a = left.callbacks[index];
                const s_lua_runtime_callback_record& b = right.callbacks[index];
                if (a.kind != b.kind ||
                    a.extension_name != b.extension_name ||
                    a.schema != b.schema ||
                    a.registration_ordinal != b.registration_ordinal) {
                    return false;
                }
            }
            return true;
        }

        bool Has_Lua_Identity_(const s_lua_registry* registry) {
            return !registry->runtime_packages.empty();
        }

        bool Package_Version_Changed_(const s_lua_registry* expected,
            const s_lua_registry* actual,
            const std::string& package_id) {
            return !config::Semantic_Versions_Equal(
                Package_Version_(expected, package_id),
                Package_Version_(actual, package_id));
        }

        bool Equal_Runtime_Package_For_Load_(
            const s_lua_runtime_package_record& left,
            const s_lua_runtime_package_record& right,
            bool upgraded) {
            if (left.package_id != right.package_id || left.api != right.api ||
                left.services.size() != right.services.size()) {
                return false;
            }
            for (size_t index = 0; index < left.services.size(); ++index) {
                if (left.services[index].name != right.services[index].name ||
                    left.services[index].version != right.services[index].version) {
                    return false;
                }
            }
            if (upgraded) return true;
            if (left.storage_version != right.storage_version ||
                left.migrations.size() != right.migrations.size() ||
                left.callbacks.size() != right.callbacks.size()) {
                return false;
            }
            for (size_t index = 0; index < left.migrations.size(); ++index) {
                const s_lua_runtime_migration_record& a = left.migrations[index];
                const s_lua_runtime_migration_record& b = right.migrations[index];
                if (a.from != b.from || a.to != b.to || a.path != b.path) {
                    return false;
                }
            }
            for (size_t index = 0; index < left.callbacks.size(); ++index) {
                const s_lua_runtime_callback_record& a = left.callbacks[index];
                const s_lua_runtime_callback_record& b = right.callbacks[index];
                if (a.kind != b.kind ||
                    a.extension_name != b.extension_name ||
                    a.schema != b.schema ||
                    a.registration_ordinal != b.registration_ordinal) {
                    return false;
                }
            }
            return true;
        }

    } // namespace

    bool Compare_Registry_Sources(const s_lua_registry* expected,
        const s_lua_registry* actual,
        std::string* diagnostic) {
        if (expected == nullptr || actual == nullptr || diagnostic == nullptr) {
            return false;
        }
        const std::vector<std::string> left_packages =
            Source_Package_Ids_(expected);
        const std::vector<std::string> right_packages =
            Source_Package_Ids_(actual);
        std::vector<std::string> packages = left_packages;
        packages.insert(
            packages.end(), right_packages.begin(), right_packages.end());
        std::sort(packages.begin(), packages.end());
        packages.erase(std::unique(packages.begin(), packages.end()),
            packages.end());
        for (const std::string& package_id : packages) {
            const std::string expected_version =
                Package_Version_(expected, package_id);
            const std::string actual_version =
                Package_Version_(actual, package_id);
            if (!expected_version.empty() && !actual_version.empty() &&
                !config::Semantic_Versions_Equal(
                    expected_version, actual_version)) {
                continue;
            }
            const std::vector<s_lua_runtime_source_record> left_sources =
                Package_Sources_(expected, package_id);
            const std::vector<s_lua_runtime_source_record> right_sources =
                Package_Sources_(actual, package_id);
            if (left_sources.size() != right_sources.size()) {
                return Mismatch_(diagnostic,
                    Script_Set_Mismatch_(package_id, left_sources.size(), right_sources.size()));
            }
            for (size_t index = 0; index < left_sources.size(); ++index) {
                if (left_sources[index].path != right_sources[index].path) {
                    return Mismatch_(diagnostic,
                        Script_Set_Mismatch_(package_id, left_sources.size(), right_sources.size()));
                }
                if (left_sources[index].source_hash !=
                    right_sources[index].source_hash) {
                    return Mismatch_(diagnostic,
                        Script_Content_Mismatch_(package_id));
                }
            }
        }
        diagnostic->clear();
        return true;
    }

    bool Compare_Registry_Fingerprints(const s_lua_registry* expected,
        const s_lua_registry* actual,
        std::string* diagnostic) {
        if (expected == nullptr || actual == nullptr || diagnostic == nullptr) {
            return false;
        }
        if (!Compare_Runtime_Versions_(expected, actual, diagnostic)) return false;
        if (expected->packages_high_to_low_priority.size() !=
            actual->packages_high_to_low_priority.size()) {
            return Mismatch_(diagnostic,
                Package_List_Mismatch_(expected, actual));
        }
        for (size_t index = 0;
             index < expected->packages_high_to_low_priority.size();
             ++index) {
            const s_lua_package_record& left =
                expected->packages_high_to_low_priority[index];
            const s_lua_package_record& right =
                actual->packages_high_to_low_priority[index];
            if (left.id != right.id) {
                return Mismatch_(diagnostic,
                    Package_List_Mismatch_(expected, actual));
            }
            if (!config::Semantic_Versions_Equal(
                    left.version, right.version)) {
                return Mismatch_(diagnostic,
                    "Mod " + Quoted_(left.id) + " version differs.\nRequired version: " +
                        left.version + ".\nLoaded version: " + right.version + ".");
            }
        }
        if (expected->runtime_packages.size() != actual->runtime_packages.size()) {
            return Mismatch_(diagnostic,
                "The mods providing saved script data differ.\nRequired mods: " + Mod_List_(Source_Package_Ids_(expected)) +
                    ".\nLoaded mods: " + Mod_List_(Source_Package_Ids_(actual)) + ".");
        }
        for (size_t index = 0; index < expected->runtime_packages.size();
             ++index) {
            if (!Equal_Runtime_Package_(expected->runtime_packages[index],
                    actual->runtime_packages[index])) {
                return Mismatch_(diagnostic,
                    Runtime_Package_Mismatch_(expected->runtime_packages[index], actual->runtime_packages[index]));
            }
        }
        if (expected->prototype_identity != actual->prototype_identity) {
            return Mismatch_(diagnostic,
                "Mod-defined gameplay data differs from the required configuration. Use matching mod versions and settings.");
        }
        if (expected->synchronized_config_hash !=
            actual->synchronized_config_hash) {
            return Mismatch_(diagnostic,
                "Gameplay rules differ from the required configuration. Use matching mod versions and gameplay settings.");
        }
        const std::vector<s_lua_runtime_source_record> left_sources =
            Source_Inventory_(expected);
        const std::vector<s_lua_runtime_source_record> right_sources =
            Source_Inventory_(actual);
        if (left_sources.size() != right_sources.size()) {
            return Mismatch_(diagnostic,
                Registry_Script_Mismatch_(expected, actual));
        }
        for (size_t index = 0; index < left_sources.size(); ++index) {
            if (left_sources[index].path != right_sources[index].path) {
                return Mismatch_(diagnostic,
                    Registry_Script_Mismatch_(expected, actual));
            }
            if (left_sources[index].source_hash !=
                right_sources[index].source_hash) {
                return Mismatch_(diagnostic,
                    Registry_Script_Mismatch_(expected, actual));
            }
        }
        for (size_t package_index = 0;
             package_index < expected->runtime_packages.size();
             ++package_index) {
            const auto& left =
                expected->runtime_packages[package_index].sources;
            const auto& right = actual->runtime_packages[package_index].sources;
            if (left.size() != right.size()) {
                return Mismatch_(diagnostic,
                    Registry_Script_Mismatch_(expected, actual));
            }
            for (size_t source_index = 0; source_index < left.size();
                 ++source_index) {
                if (left[source_index].path != right[source_index].path ||
                    left[source_index].source_hash !=
                        right[source_index].source_hash) {
                    return Mismatch_(diagnostic,
                        Registry_Script_Mismatch_(expected, actual));
                }
            }
        }
        if (expected->fingerprint != actual->fingerprint ||
            expected->fingerprint.empty()) {
            return Mismatch_(diagnostic, "Mod compatibility checks failed. Use matching mod files and a compatible game version.");
        }
        diagnostic->clear();
        return true;
    }

    bool Compare_Registry_Save_Compatibility(const s_lua_registry* expected,
        const s_lua_registry* actual,
        bool allow_source_hash_mismatch,
        std::string* diagnostic,
        bool require_synchronized_config_hash) {
        if (expected == nullptr || actual == nullptr || diagnostic == nullptr) {
            return false;
        }
        if (!Has_Lua_Identity_(expected) && !Has_Lua_Identity_(actual)) {
            diagnostic->clear();
            return true;
        }
        if (!Compare_Runtime_Versions_(expected, actual, diagnostic)) return false;
        if (expected->packages_high_to_low_priority.size() !=
            actual->packages_high_to_low_priority.size()) {
            return Mismatch_(diagnostic, Package_List_Mismatch_(expected, actual));
        }
        for (size_t index = 0;
             index < expected->packages_high_to_low_priority.size(); ++index) {
            if (expected->packages_high_to_low_priority[index].id !=
                actual->packages_high_to_low_priority[index].id) {
                return Mismatch_(diagnostic, Package_List_Mismatch_(expected, actual));
            }
        }
        if (expected->runtime_packages.size() != actual->runtime_packages.size()) {
            return Mismatch_(diagnostic,
                "The mods providing saved script data differ.\nRequired mods: " + Mod_List_(Source_Package_Ids_(expected)) +
                    ".\nLoaded mods: " + Mod_List_(Source_Package_Ids_(actual)) + ".");
        }
        for (size_t index = 0; index < expected->runtime_packages.size();
             ++index) {
            const s_lua_runtime_package_record& left =
                expected->runtime_packages[index];
            const s_lua_runtime_package_record& right =
                actual->runtime_packages[index];
            const bool upgraded = !config::Semantic_Versions_Equal(
                left.package_version, right.package_version);
            if (!Equal_Runtime_Package_For_Load_(left, right, upgraded)) {
                return Mismatch_(diagnostic,
                    Runtime_Package_Mismatch_(left, right));
            }
        }
        if (expected->prototype_identity != actual->prototype_identity) {
            return Mismatch_(diagnostic, "Mod-defined gameplay data differs from the required configuration. Use matching mod versions and settings.");
        }
        if (require_synchronized_config_hash &&
            expected->synchronized_config_hash !=
            actual->synchronized_config_hash) {
            return Mismatch_(diagnostic,
                "Gameplay rules differ from the required configuration. Use matching mod versions and gameplay settings.");
        }
        const std::vector<std::string> expected_packages =
            Source_Package_Ids_(expected);
        const std::vector<std::string> actual_packages =
            Source_Package_Ids_(actual);
        if (expected_packages != actual_packages) {
            return Mismatch_(diagnostic, "The mods providing scripts differ.\nRequired mods: " + Mod_List_(expected_packages) + ".\nLoaded mods: " + Mod_List_(actual_packages) + ".");
        }
        for (const std::string& package_id : expected_packages) {
            const bool upgraded =
                Package_Version_Changed_(expected, actual, package_id);
            if (!upgraded) {
                const std::vector<s_lua_runtime_source_record> left_sources =
                    Package_Sources_(expected, package_id);
                const std::vector<s_lua_runtime_source_record> right_sources =
                    Package_Sources_(actual, package_id);
                if (left_sources.size() != right_sources.size()) {
                    return Mismatch_(diagnostic,
                        Script_Set_Mismatch_(package_id, left_sources.size(), right_sources.size()));
                }
                for (size_t index = 0; index < left_sources.size(); ++index) {
                    if (left_sources[index].path != right_sources[index].path) {
                        return Mismatch_(diagnostic,
                            Script_Set_Mismatch_(package_id, left_sources.size(), right_sources.size()));
                    }
                    if (!allow_source_hash_mismatch &&
                        left_sources[index].source_hash !=
                            right_sources[index].source_hash) {
                        return Mismatch_(diagnostic,
                            Script_Content_Mismatch_(package_id));
                    }
                }
            }
        }
        diagnostic->clear();
        return true;
    }

} // namespace orion2re::lua