#include "pch.h"

#include "startup/game_discovery.h"
#include "game/file_io.h"
#include "game/sha256.h"

#include <algorithm>
#include <fstream>
#include <map>
#include <set>
#include <yyjson.h>

namespace startup {
    namespace {
        namespace fs = std::filesystem;
        constexpr size_t TEXT_LIMIT = 1024 * 1024;
        constexpr size_t HASH_LIMIT = 8 * 1024 * 1024;

        std::string Lower_(std::string text) {
            for (char& ch : text)
                if (ch >= 'A' && ch <= 'Z') ch += 'a' - 'A';
            return text;
        }

        enum e_children {
            CHILDREN_LAYOUT,
            CHILDREN_STARTUP_ASSETS,
        };

        std::vector<fs::path> Children_(const fs::path& root, e_children kind = CHILDREN_LAYOUT) {
            constexpr size_t MAX_CHILDREN = 512;
            std::set<fs::path> result;
            std::error_code error;
            fs::directory_iterator it(root, fs::directory_options::skip_permission_denied, error);
            for (; !error && it != fs::directory_iterator(); it.increment(error)) {
                const auto name = Lower_(file_io::Text(it->path().filename()));
                if (kind == CHILDREN_STARTUP_ASSETS) {
                    if (name != "patch13.lbx" && name != "fonts.lbx" && name != "diplomat.lbx" &&
                        name != "buffer0.lbx" && name != "gstar.lbx" && name != "orioncd.ini") continue;
                } else if (!name.ends_with(".app") && !name.ends_with(".boxer") &&
                    name.find("orion") == std::string::npos && name != "moo2") {
                    continue;
                }
                result.insert(it->path());
                if (result.size() > MAX_CHILDREN) result.erase(std::prev(result.end()));
            }
            return {result.begin(), result.end()};
        }

        bool Read_(const fs::path& path, size_t limit, std::string* text) {
            std::error_code error;
            if (!fs::is_regular_file(path, error)) return false;
            const auto size = fs::file_size(path, error);
            if (error || size > limit) return false;
            std::ifstream file(path, std::ios::binary);
            text->resize(static_cast<size_t>(size));
            if (size != 0) file.read(text->data(), static_cast<std::streamsize>(size));
            return file.good() && file.peek() == std::char_traits<char>::eof();
        }

        struct s_keyvalue {
            std::string key;
            std::string value;
        };

        // Bounded KeyValues tokens, including comments, escaped quotes and Windows separators.
        std::vector<s_keyvalue> Keyvalues_(const std::string& text) {
            std::vector<std::string> tokens;
            size_t pos = 0;
            int depth = 0;
            while (pos < text.size() && tokens.size() < 32768) {
                const unsigned char ch = text[pos];
                if (ch <= ' ') {
                    ++pos;
                    continue;
                }
                if (ch == '/' && pos + 1 < text.size() && text[pos + 1] == '/') {
                    while (pos < text.size() && text[pos] != '\n') ++pos;
                    continue;
                }
                if (ch == '{' || ch == '}') {
                    depth += ch == '{' ? 1 : -1;
                    if (depth < 0 || depth > 32) return {};
                    tokens.emplace_back(1, static_cast<char>(ch));
                    ++pos;
                    continue;
                }
                std::string token;
                if (ch == '"') {
                    ++pos;
                    bool closed = false;
                    while (pos < text.size()) {
                        char next = text[pos++];
                        if (next == '"') {
                            closed = true;
                            break;
                        }
                        if (next == '\\' && pos < text.size() && (text[pos] == '\\' || text[pos] == '"')) next = text[pos++];
                        if (next == '\0') return {};
                        token += next;
                    }
                    if (!closed) return {};
                } else {
                    while (pos < text.size() && static_cast<unsigned char>(text[pos]) > ' ' && text[pos] != '{' && text[pos] != '}') {
                        token += text[pos++];
                    }
                }
                tokens.push_back(std::move(token));
            }
            if (depth != 0) return {};
            std::vector<s_keyvalue> values;
            for (size_t index = 0; index + 1 < tokens.size();) {
                if (tokens[index] == "{" || tokens[index] == "}") {
                    ++index;
                    continue;
                }
                if (tokens[index + 1] == "{") {
                    index += 2;
                    continue;
                }
                if (tokens[index + 1] == "}") {
                    ++index;
                    continue;
                }
                values.push_back({Lower_(tokens[index]), tokens[index + 1]});
                index += 2;
            }
            return values;
        }

        std::vector<s_keyvalue> Read_Keyvalues_(const fs::path& path) {
            std::string text;
            return Read_(path, TEXT_LIMIT, &text) ? Keyvalues_(text) : std::vector<s_keyvalue>{};
        }

        void Add_App_Layouts_(const fs::path& app, std::vector<fs::path>* paths) {
            const auto resources = app / "Contents/Resources";
            paths->push_back(resources / "game");
            for (const auto& base : {resources, resources / "game"}) {
                for (const auto& child : Children_(base)) {
                    if (Lower_(file_io::Text(child.extension())) != ".boxer") continue;
                    paths->push_back(child / "C.harddisk");
                    paths->push_back(child / "Contents/Resources/C.harddisk");
                }
            }
        }

        void Heroic_Paths_(yyjson_val* value, int depth, std::vector<s_game_candidate>* candidates) {
            if (value == nullptr || depth > 16 || candidates->size() >= 128) return;
            if (yyjson_is_obj(value)) {
                yyjson_val* installed = yyjson_obj_get(value, "install_path");
                if (yyjson_is_str(installed)) {
                    const std::string path(yyjson_get_str(installed), yyjson_get_len(installed));
                    if (path.find('\0') == std::string::npos && file_io::Path(path).is_absolute()) candidates->push_back({file_io::Path(path), "Heroic"});
                }
                size_t index, max;
                yyjson_val *key, *child;
                yyjson_obj_foreach(value, index, max, key, child) {
                    Heroic_Paths_(child, depth + 1, candidates);
                }
            } else if (yyjson_is_arr(value)) {
                size_t index, max;
                yyjson_val* child;
                yyjson_arr_foreach(value, index, max, child) {
                    Heroic_Paths_(child, depth + 1, candidates);
                }
            }
        }
    } // namespace

    s_game_validation Validate_Game(const fs::path& directory, const std::vector<s_game_fingerprint>& fingerprints, bool allow_cd) {
        s_game_validation result;
        fs::path patch, fonts, diplomat, cd_ini;
        std::vector<std::string> seen;
        const auto primary_files = Children_(directory, CHILDREN_STARTUP_ASSETS);
        for (const auto& file : primary_files) {
            const auto name = Lower_(file_io::Text(file.filename()));
            if (name == "orioncd.ini") cd_ini = file;
            fs::path* target = name == "patch13.lbx" ? &patch : name == "fonts.lbx" ? &fonts
                : name == "diplomat.lbx"                                            ? &diplomat
                                                                                    : nullptr;
            if (target == nullptr) continue;
            std::error_code error;
            if (std::find(seen.begin(), seen.end(), name) != seen.end()) {
                result.diagnostic = "Ambiguous file names differing only by case: " + name;
                return result;
            }
            seen.push_back(name);
            if (fs::is_regular_file(file, error) && fs::file_size(file, error) > 0 && !error) *target = file;
        }
        // Preserve explicit legacy split/CD installs, without mixing detected store copies.
        if (allow_cd && !cd_ini.empty()) {
            std::string text;
            if (Read_(cd_ini, 4096, &text)) {
                const size_t newline = text.find_first_of("\r\n");
                if (newline != std::string::npos) text.resize(newline);
                if (!text.empty() && text.find('\0') == std::string::npos) {
                    auto cd = file_io::Path(text);
                    if (!cd.is_absolute()) cd = directory / cd;
                    if (cd.has_relative_path() && !cd.has_filename()) cd = cd.parent_path();
                    std::error_code error;
                    // Some installs point the CD fallback at the game itself. Do not
                    // mount or protect that directory a second time under another name.
                    if (fs::is_directory(cd, error) && !fs::equivalent(directory, cd, error)) {
                        result.legacy_cd_directory = cd;
                    }
                }
            }
        }
        const auto fallback_files = result.legacy_cd_directory.empty() ? std::vector<fs::path>{} : Children_(result.legacy_cd_directory, CHILDREN_STARTUP_ASSETS);
        if (diplomat.empty()) {
            for (const auto& file : fallback_files) {
                std::error_code error;
                if (Lower_(file_io::Text(file.filename())) == "diplomat.lbx" && fs::is_regular_file(file, error) &&
                    fs::file_size(file, error) > 0 && !error) {
                    diplomat = file;
                    break;
                }
            }
        }
        if (diplomat.empty() || patch.empty() || fonts.empty()) {
            result.diagnostic = "Original MOO2 1.31 data required; missing or empty ";
            result.diagnostic += diplomat.empty() ? "DIPLOMAT.LBX" : patch.empty() ? "PATCH13.LBX"
                                                                                   : "FONTS.LBX";
            return result;
        }
        std::string data;
        if (!Read_(patch, HASH_LIMIT, &data)) {
            result.diagnostic = "Cannot read PATCH13.LBX (maximum 8 MiB).";
            return result;
        }
        result.patch_sha256 = orion2re::crypto::sha256_hex(data);
        if (!Read_(fonts, HASH_LIMIT, &data)) {
            result.diagnostic = "Cannot read FONTS.LBX (maximum 8 MiB).";
            return result;
        }
        result.fonts_sha256 = orion2re::crypto::sha256_hex(data);
        std::ifstream probe(diplomat, std::ios::binary);
        if (!probe.good()) {
            result.diagnostic = "Cannot read DIPLOMAT.LBX.";
            return result;
        }
        // These locale-neutral originals are needed by core picture loading.
        for (const char* name : {"BUFFER0.LBX", "GSTAR.LBX"}) {
            const auto find = [&](const std::vector<fs::path>& files) {
                for (const auto& path : files) {
                    if (Lower_(file_io::Text(path.filename())) != Lower_(name)) continue;
                    std::error_code error;
                    return fs::is_regular_file(path, error) && fs::file_size(path, error) > 0 && !error && std::ifstream(path, std::ios::binary).good();
                }
                return false;
            };
            if (!find(primary_files) && !find(fallback_files)) {
                result.diagnostic = std::string("Missing or unreadable startup asset: ") + name;
                return result;
            }
        }
        result.usable = true;
        // Reference pair measured from the maintainer's local MOO2 installation.
        // Also matched against the Steam macOS 410980 installation during validation.
        // This identifies only these assets, not an entire edition or installer version.
        const std::vector<s_game_fingerprint> reference = {
            {"reference MOO2 assets", "79aa4be4825299c7cf2ac4886069979e3979157304ef1769c59b2082be26d913", "3911674922cf2d736c6d9addd3e760ec8e4df27f33e76c7f3227e1414b25fbae"},
        };
        for (const auto& fingerprint : fingerprints.empty() ? reference : fingerprints) {
            if (result.patch_sha256 == fingerprint.patch_sha256 && result.fonts_sha256 == fingerprint.fonts_sha256) {
                result.profile = fingerprint.name;
                return result;
            }
        }
        result.diagnostic = "Unrecognized or modified game assets; the small fingerprint does not match a known reference.";
        return result;
    }

    namespace {
        bool Resolve_Layout_(const fs::path& selection, fs::path* directory, s_game_validation* validation, std::map<fs::path, s_game_validation>* checked, const std::vector<s_game_fingerprint>& fingerprints) {
            *validation = {};
            std::error_code error;
            if (selection.empty()) return false;
            auto root = fs::absolute(selection, error);
            if (error) return false;
            if (root.filename().empty()) root = root.parent_path();
            if (fs::is_regular_file(root, error)) root = root.parent_path();
            std::vector<fs::path> paths = {root, root / "game", root / "MOO2", root / "orion2"};
            if (Lower_(file_io::Text(root.extension())) == ".app") Add_App_Layouts_(root, &paths);
            for (const auto& child : Children_(root)) {
                if (Lower_(file_io::Text(child.extension())) == ".app") {
                    Add_App_Layouts_(child, &paths);
                } else {
                    const auto name = Lower_(file_io::Text(child.filename()));
                    if (name.find("orion") != std::string::npos || name == "moo2") {
                        paths.push_back(child);
                        paths.push_back(child / "game");
                    }
                }
            }
            for (const auto& path : paths) {
                if (!fs::is_directory(path, error)) continue;
                s_game_validation check;
                if (checked != nullptr) {
                    const auto key = fs::canonical(path, error);
                    if (error) continue;
                    auto [entry, inserted] = checked->try_emplace(key);
                    if (inserted) entry->second = Validate_Game(path, fingerprints, false);
                    check = entry->second;
                } else {
                    check = Validate_Game(path);
                }
                if (check.usable) {
                    if (!validation->usable || !check.profile.empty()) {
                        *directory = path;
                        *validation = std::move(check);
                    }
                    if (checked == nullptr || !validation->profile.empty()) return true;
                } else if (!validation->usable && (validation->diagnostic.empty() || check.diagnostic.find("PATCH13") != std::string::npos)) {
                    *validation = std::move(check);
                }
            }
            if (validation->diagnostic.empty() && !validation->usable) validation->diagnostic = "No accessible game directory was found.";
            return validation->usable;
        }
    } // namespace

    bool Resolve_Game_Layout(const fs::path& selection, fs::path* directory, s_game_validation* validation) {
        return Resolve_Layout_(selection, directory, validation, nullptr, {});
    }

    void Collect_Steam_Candidates(const s_platform_context* context, std::vector<s_game_candidate>* candidates) {
        std::vector<fs::path> libraries;
        for (const auto& steam : context->steam_roots) {
            libraries.push_back(steam);
            for (const auto& value : Read_Keyvalues_(steam / "steamapps/libraryfolders.vdf")) {
                const bool old_form = !value.key.empty() && value.key.find_first_not_of("0123456789") == std::string::npos;
                if ((value.key == "path" || old_form) && libraries.size() < 128 && file_io::Path(value.value).is_absolute()) {
                    libraries.push_back(file_io::Path(value.value));
                }
            }
        }
        for (const auto& library : libraries) {
            std::string install = "Master of Orion 2";
            for (const auto& value : Read_Keyvalues_(library / "steamapps/appmanifest_410980.acf")) {
                if (value.key == "installdir") install = value.value;
            }
            if (install.empty() || install == "." || install == ".." || install.find_first_of("/\\:\0", 0, 4) != std::string::npos) continue;
            candidates->push_back({library / "steamapps/common" / file_io::Path(install), "Steam"});
        }
    }

    void Collect_Gog_Candidates(const s_platform_context* context, std::vector<s_game_candidate>* candidates) {
        for (const auto& root : context->game_roots) {
            candidates->push_back({root.path, root.source});
            for (const auto& child : Children_(root.path)) {
                const auto name = Lower_(file_io::Text(child.filename()));
                std::error_code error;
                const bool metadata = fs::is_regular_file(child / "Contents/Resources/goggame-1207661633.info", error);
                if (name.find("orion") != std::string::npos || name == "moo2" || metadata) candidates->push_back({child, root.source});
            }
        }
    }

    void Collect_Heroic_Candidates(const s_platform_context* context, std::vector<s_game_candidate>* candidates) {
        if (context->home.empty()) return;
        std::vector<fs::path> configs = {context->home / ".config/heroic", context->home / ".var/app/com.heroicgameslauncher.hgl/config/heroic", context->home / "Library/Application Support/heroic"};
        const char* config_home = SDL_getenv("XDG_CONFIG_HOME");
        if (config_home != nullptr && file_io::Path(config_home).is_absolute()) configs.insert(configs.begin(), file_io::Path(config_home) / "heroic");
        for (const auto& config : configs) {
            std::string text;
            if (!Read_(config / "gog_store/installed.json", TEXT_LIMIT, &text)) continue;
            yyjson_doc* doc = yyjson_read(text.data(), text.size(), 0);
            if (doc != nullptr) {
                Heroic_Paths_(yyjson_doc_get_root(doc), 0, candidates);
                yyjson_doc_free(doc);
            }
        }
    }

    std::vector<s_game_detector> Default_Game_Detectors() {
        return {{"GOG", Collect_Gog_Candidates}, {"Steam", Collect_Steam_Candidates}, {"Heroic", Collect_Heroic_Candidates}};
    }

    std::vector<s_detected_game> Discover_Games(const s_platform_context* context, const std::vector<s_game_detector>& detectors, const std::vector<s_game_fingerprint>& fingerprints) {
        std::vector<s_game_candidate> candidates;
        std::vector<s_detected_game> result;
        std::map<fs::path, s_game_validation> checked;
        std::vector<fs::path> seen;
        for (const auto& detector : detectors) detector.collect(context, &candidates);
        for (const auto& candidate : candidates) {
            fs::path game;
            s_game_validation check;
            if (!candidate.directory.is_absolute() || !Resolve_Layout_(candidate.directory, &game, &check, &checked, fingerprints)) continue;
            std::error_code error;
            const auto canonical = fs::weakly_canonical(game, error);
            if (error || std::find(seen.begin(), seen.end(), canonical) != seen.end()) continue;
            seen.push_back(canonical);
            result.push_back({game, candidate.source, std::move(check)});
        }
        return result;
    }

} // namespace startup
