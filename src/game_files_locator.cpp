#include "pch.h"

#include <algorithm>
#include <filesystem>
#include <fstream>

#include "game_files_locator.h"
#include "utf8_path.h"

namespace startup {
    namespace {
        namespace fs = std::filesystem;

        constexpr const char* k_diplomat_file = "DIPLOMAT.LBX";
        constexpr const char* k_patch_file = "PATCH13.LBX";
        constexpr size_t k_max_text_file_size = 1024 * 1024;
        constexpr int k_max_vdf_depth = 32;
        constexpr size_t k_max_steam_libraries = 64;
        constexpr const char* k_steam_app_id = "410980";
        constexpr const char* k_steam_default_install_directory = "Master of Orion 2";
        constexpr const char* k_gog_info_file = "goggame-1207661633.info";

        struct s_vdf_node {
            std::string key;
            std::string value;
            bool is_block = false;
            std::vector<s_vdf_node> children;
        };

        struct s_candidate_state {
            bool saw_diplomat_only = false;
        };

        std::string Lower_(std::string text) {
            std::transform(text.begin(), text.end(), text.begin(),
                [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
            return text;
        }

        bool Has_Extension_(const fs::path& path, const char* extension) {
            return Lower_(Path_To_Utf8(path.extension())) == extension;
        }

        // Links are followed: an app placed in Applications is often a link. Nothing here
        // recurses, so a loop or a dangling link is just not a directory.
        bool Is_Directory_(const fs::path& path) {
            std::error_code error;
            return fs::is_directory(path, error) && !error;
        }

        // Sorted child paths, so results do not depend on directory order.
        std::vector<fs::path> List_Directory_(const fs::path& directory) {
            std::vector<fs::path> entries;
            std::error_code error;
            fs::directory_iterator iterator(directory, fs::directory_options::skip_permission_denied, error);
            for (; !error && iterator != fs::directory_iterator(); iterator.increment(error)) {
                entries.push_back(iterator->path());
            }
            std::sort(entries.begin(), entries.end());
            return entries;
        }

        std::vector<fs::path> List_Directories_With_Extension_(const fs::path& directory, const char* extension) {
            std::vector<fs::path> result;
            for (const fs::path& entry : List_Directory_(directory)) {
                if (Has_Extension_(entry, extension) && Is_Directory_(entry)) result.push_back(entry);
            }
            return result;
        }

        // One listing looks for both files.
        bool Check_Directory_(const fs::path& directory, bool* has_diplomat) {
            static const std::string diplomat_name = Lower_(k_diplomat_file);
            static const std::string patch_name = Lower_(k_patch_file);
            bool diplomat = false;
            bool patch = false;
            for (const fs::path& entry : List_Directory_(directory)) {
                const std::string name = Lower_(Path_To_Utf8(entry.filename()));
                const bool is_diplomat = name == diplomat_name;
                const bool is_patch = name == patch_name;
                if (!is_diplomat && !is_patch) continue;
                std::error_code error;
                if (!fs::is_regular_file(entry, error) || error) continue;
                (is_diplomat ? diplomat : patch) = true;
            }
            if (has_diplomat != nullptr) *has_diplomat = diplomat;
            return diplomat && patch;
        }

        bool Try_Directory_(const fs::path& directory, s_candidate_state* state, std::string* result) {
            std::error_code error;
            if (!fs::is_directory(directory, error) || error) return false;
            bool has_diplomat = false;
            if (!Check_Directory_(directory, &has_diplomat)) {
                if (has_diplomat) state->saw_diplomat_only = true;
                return false;
            }
            const fs::path absolute = fs::absolute(directory, error).lexically_normal();
            *result = Path_To_Utf8(error ? directory : absolute);
            return true;
        }

        void Add_App_Candidates_(const fs::path& app, std::vector<fs::path>* candidates) {
            const fs::path resources = app / "Contents" / "Resources";
            candidates->push_back(resources / "game");
            for (const fs::path& boxer : List_Directories_With_Extension_(resources, ".boxer")) {
                candidates->push_back(boxer / "C.harddisk");
            }
            for (const fs::path& boxer : List_Directories_With_Extension_(resources / "game", ".boxer")) {
                candidates->push_back(boxer / "Contents" / "Resources" / "C.harddisk");
            }
        }

        std::string Read_Text_File_(const fs::path& path) {
            std::error_code error;
            if (!fs::is_regular_file(path, error) || error) return {};
            std::ifstream input(path, std::ios::binary);
            if (!input.good()) return {};
            std::string text(k_max_text_file_size, '\0');
            input.read(text.data(), static_cast<std::streamsize>(text.size()));
            text.resize(static_cast<size_t>(std::max<std::streamsize>(input.gcount(), 0)));
            return text;
        }

        struct s_vdf_reader {
            const std::string* text = nullptr;
            size_t position = 0;
        };

        // Tolerant Valve KeyValues tokenizer/parser: quotes, escapes, // comments, nesting; stops quietly on bad input.
        bool Next_Vdf_Token_(s_vdf_reader* reader, std::string* token, bool* quoted) {
            const std::string& text = *reader->text;
            size_t& position = reader->position;
            token->clear();
            *quoted = false;
            while (position < text.size()) {
                const char c = text[position];
                if (c == ' ' || c == '\t' || c == '\r' || c == '\n') {
                    ++position;
                } else if (c == '/' && position + 1 < text.size() && text[position + 1] == '/') {
                    while (position < text.size() && text[position] != '\n') ++position;
                } else {
                    break;
                }
            }
            if (position >= text.size()) return false;
            const char first = text[position];
            if (first == '{' || first == '}') {
                *token = std::string(1, first);
                ++position;
                return true;
            }
            if (first == '"') {
                *quoted = true;
                ++position;
                while (position < text.size() && text[position] != '"') {
                    char c = text[position++];
                    if (c == '\\' && position < text.size()) {
                        const char escaped = text[position++];
                        c = escaped == 'n' ? '\n' : escaped == 't' ? '\t' : escaped;
                    }
                    token->push_back(c);
                }
                if (position >= text.size()) return false; // truncated string
                ++position;
                return true;
            }
            while (position < text.size()) {
                const char c = text[position];
                if (c == ' ' || c == '\t' || c == '\r' || c == '\n' || c == '{' || c == '}' || c == '"') break;
                token->push_back(c);
                ++position;
            }
            return true;
        }

        void Parse_Vdf_Block_(s_vdf_reader* reader, s_vdf_node* parent, int depth) {
            while (true) {
                std::string key;
                bool quoted_key = false;
                if (!Next_Vdf_Token_(reader, &key, &quoted_key)) return;
                if (!quoted_key && key == "}") return;
                if (!quoted_key && key == "{") return;
                std::string value;
                bool quoted_value = false;
                if (!Next_Vdf_Token_(reader, &value, &quoted_value)) return;
                s_vdf_node node;
                node.key = key;
                if (!quoted_value && value == "{") {
                    node.is_block = true;
                    if (depth >= k_max_vdf_depth) {
                        reader->position = reader->text->size();
                        return;
                    }
                    Parse_Vdf_Block_(reader, &node, depth + 1);
                } else if (!quoted_value && value == "}") {
                    return;
                } else {
                    node.value = value;
                }
                parent->children.push_back(std::move(node));
            }
        }

        s_vdf_node Parse_Vdf_(const std::string& text) {
            s_vdf_node root;
            root.is_block = true;
            s_vdf_reader reader;
            reader.text = &text;
            Parse_Vdf_Block_(&reader, &root, 0);
            return root;
        }

        const s_vdf_node* Find_Child_(const s_vdf_node& node, const char* key, bool block) {
            const std::string wanted = Lower_(key);
            for (const s_vdf_node& child : node.children) {
                if (child.is_block == block && Lower_(child.key) == wanted) return &child;
            }
            return nullptr;
        }

        bool Is_Numeric_(const std::string& text) {
            return !text.empty() && std::all_of(text.begin(), text.end(), [](unsigned char c) { return std::isdigit(c) != 0; });
        }

        // Libraries from libraryfolders.vdf. An apps block that omits the game excludes the library.
        std::vector<std::string> Read_Steam_Libraries_(const fs::path& steam) {
            std::vector<std::string> libraries;
            libraries.push_back(Path_To_Utf8(steam));
            const s_vdf_node root = Parse_Vdf_(Read_Text_File_(steam / "steamapps" / "libraryfolders.vdf"));
            const s_vdf_node* folders = Find_Child_(root, "libraryfolders", true);
            if (folders == nullptr) return libraries;
            for (const s_vdf_node& entry : folders->children) {
                if (!Is_Numeric_(entry.key)) continue;
                std::string path;
                if (entry.is_block) {
                    const s_vdf_node* path_node = Find_Child_(entry, "path", false);
                    if (path_node == nullptr) continue;
                    path = path_node->value;
                    const s_vdf_node* apps = Find_Child_(entry, "apps", true);
                    if (apps != nullptr && Find_Child_(*apps, k_steam_app_id, false) == nullptr) continue;
                } else {
                    path = entry.value;
                }
                if (path.empty()) continue;
                if (libraries.size() >= k_max_steam_libraries) break;
                if (std::find(libraries.begin(), libraries.end(), path) == libraries.end()) libraries.push_back(path);
            }
            return libraries;
        }

        std::string Read_Steam_Install_Directory_(const fs::path& library) {
            const s_vdf_node root = Parse_Vdf_(Read_Text_File_(library / "steamapps" / "appmanifest_410980.acf"));
            const s_vdf_node* state = Find_Child_(root, "AppState", true);
            const s_vdf_node* installdir = state != nullptr ? Find_Child_(*state, "installdir", false) : nullptr;
            return installdir != nullptr ? installdir->value : k_steam_default_install_directory;
        }

        bool Is_Safe_Install_Directory_(const std::string& name) {
            return !name.empty() && name != "." && name.find('/') == std::string::npos && name.find('\\') == std::string::npos &&
                name.find("..") == std::string::npos;
        }

        bool Discover_Gog_(const std::vector<std::string>& application_directories, std::string* directory) {
            for (const std::string& applications : application_directories) {
                if (applications.empty()) continue;
                for (const fs::path& app : List_Directories_With_Extension_(Utf8_To_Path(applications), ".app")) {
                    std::error_code error;
                    const std::string name = Lower_(Path_To_Utf8(app.filename()));
                    const bool named = name.rfind("master of orion 2", 0) == 0 || name.rfind("master of orion ii", 0) == 0;
                    if (!named && !fs::exists(app / "Contents" / "Resources" / k_gog_info_file, error)) continue;
                    if (Find_Game_Files_In(Path_To_Utf8(app), directory, nullptr)) return true;
                }
            }
            return false;
        }

        bool Discover_Steam_(const std::string& steam_directory, std::string* directory) {
            if (steam_directory.empty()) return false;
            for (const std::string& library : Read_Steam_Libraries_(Utf8_To_Path(steam_directory))) {
                const std::string installdir = Read_Steam_Install_Directory_(Utf8_To_Path(library));
                if (!Is_Safe_Install_Directory_(installdir)) continue;
                const fs::path game = Utf8_To_Path(library) / "steamapps" / "common" / Utf8_To_Path(installdir);
                if (Find_Game_Files_In(Path_To_Utf8(game), directory, nullptr)) return true;
            }
            return false;
        }
    } // namespace

    bool Is_Game_Files_Directory(const std::string& directory, std::string* missing_file) {
        bool has_diplomat = false;
        const bool found = Check_Directory_(Utf8_To_Path(directory), &has_diplomat);
        if (!found && missing_file != nullptr) *missing_file = has_diplomat ? k_patch_file : k_diplomat_file;
        return found;
    }

    bool Find_Game_Files_In(const std::string& selection, std::string* directory, std::string* missing_file) {
        if (directory == nullptr) return false;
        directory->clear();
        fs::path root = Utf8_To_Path(selection);
        // "Foo.app/" has an empty filename; judge the directory itself.
        if (!root.has_filename() && root.has_parent_path()) root = root.parent_path();
        // A file chosen inside the game folder, such as DIPLOMAT.LBX, stands for that folder.
        std::error_code file_error;
        if (fs::is_regular_file(root, file_error) && !file_error) root = root.parent_path();
        s_candidate_state state;
        std::string result;

        std::vector<fs::path> candidates;
        candidates.push_back(root);
        if (Has_Extension_(root, ".app")) Add_App_Candidates_(root, &candidates);
        for (const fs::path& app : List_Directories_With_Extension_(root, ".app")) {
            Add_App_Candidates_(app, &candidates);
        }
        for (const fs::path& candidate : candidates) {
            if (Try_Directory_(candidate, &state, &result)) {
                *directory = result;
                return true;
            }
        }
        if (missing_file != nullptr) *missing_file = state.saw_diplomat_only ? k_patch_file : k_diplomat_file;
        return false;
    }

    s_game_files_roots Default_Mac_Game_Files_Roots(const std::string& home) {
        s_game_files_roots roots;
        roots.application_directories = {"/Applications", home + "/Applications"};
        roots.steam_directory = home + "/Library/Application Support/Steam";
        roots.shared_data_directory = home + "/.local/share/orion2re/game";
        return roots;
    }

    bool Discover_Game_Files(const s_game_files_roots& roots, std::string* directory) {
        std::string found;
        if (Discover_Gog_(roots.application_directories, &found) ||
            Discover_Steam_(roots.steam_directory, &found) ||
            (!roots.shared_data_directory.empty() && Find_Game_Files_In(roots.shared_data_directory, &found, nullptr))) {
            if (directory != nullptr) *directory = found;
            return true;
        }
        return false;
    }
} // namespace startup
