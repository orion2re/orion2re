#include "pch.h"

#include "startup/application_paths.h"
#include "startup/game_discovery.h"
#include "startup/game_location.h"
#include "game/file_io.h"

#if defined(_WIN32)
#include <windows.h>
#else
#include <unistd.h>
#include <sys/stat.h>
#endif

namespace startup {
    namespace {
        namespace fs = std::filesystem;

        bool Has_Resources_(const fs::path& path) {
            std::error_code error;
            return fs::is_regular_file(path / "base.zip", error);
        }

        bool Writable_(const fs::path& directory) {
#if defined(_WIN32)
            HANDLE handle = CreateFileW(directory.c_str(), FILE_ADD_FILE, FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE, nullptr, OPEN_EXISTING, FILE_FLAG_BACKUP_SEMANTICS, nullptr);
            if (handle == INVALID_HANDLE_VALUE) return false;
            CloseHandle(handle);
            return true;
#else
            return access(directory.c_str(), W_OK | X_OK) == 0;
#endif
        }

        bool Same_(const fs::path& left, const fs::path& right) {
            std::error_code error;
            return fs::equivalent(left, right, error) && !error;
        }

        bool Within_(const fs::path& path, const fs::path& root) {
            if (path.empty() || root.empty()) return false;
            std::error_code error;
            const auto normalized = fs::weakly_canonical(path, error);
            if (error) return true;
            const auto base = fs::weakly_canonical(root, error);
            if (error) return true;
            auto item = normalized.begin();
            for (const auto& part : base) {
                if (item == normalized.end()) return false;
#if defined(_WIN32)
                if (SDL_strcasecmp(file_io::Text(*item++).c_str(), file_io::Text(part).c_str()) != 0) return false;
#else
                if (*item++ != part) return false;
#endif
            }
            return true;
        }

        bool Overlap_(const fs::path& left, const fs::path& right) {
            return Within_(left, right) || Within_(right, left);
        }

        bool Validate_Output_(const s_application_paths& paths, const fs::path& child, const fs::path& bundle,
            bool colocated, bool allow_local_resources, std::string* error) {
            const auto output = paths.writable_directory / child;
            if ((!allow_local_resources && Overlap_(output, paths.resources_directory)) || Overlap_(output, bundle) ||
                (!colocated && Overlap_(output, paths.game_directory)) || Overlap_(output, paths.legacy_cd_directory)) {
                *error = "A writable output directory overlaps distributed resources or original assets: " + file_io::Text(output);
                return false;
            }
            if (child != "mods" && !file_io::Plain_Output_Path(paths.writable_directory, child, true)) {
                *error = "A writable output directory is aliased or invalid: " + file_io::Text(output);
                return false;
            }
            return true;
        }

        bool Valid_Output_Subdir_(const std::string& subdir) {
            if (subdir.empty()) return true;
            for (const unsigned char c : subdir) {
                if (c < 0x20 || c == 0x7f || strchr("\\:<>\"|?*", c) != nullptr) return false;
            }
            const auto path = file_io::Path(subdir);
            if (path.has_root_path()) return false;
            for (const auto& part : path) {
                const auto name = file_io::Text(part);
                if (name.empty() || name.back() == '.' || name.back() == ' ') return false;
            }
            return true;
        }

        void Set_Game_(s_application_paths* paths, const fs::path& game, const std::string& source, const s_game_validation& validation, bool remember) {
            paths->game_directory = game;
            paths->legacy_cd_directory = validation.legacy_cd_directory;
            paths->game_source = source;
            paths->diagnostic = validation.profile.empty() ? validation.diagnostic : validation.profile;
            paths->remember_game = remember;
        }
    } // namespace

    bool Resolve_Application_Paths(const s_startup_options* options, const s_platform_context* context, const char* installed_datadir, const s_platform_services* services, s_application_paths* paths, bool* cancelled, std::string* error, t_resource_check check_resources) {
        *paths = {};
        *cancelled = false;
        error->clear();
        std::error_code code;
        if (!options->data_directory.empty())
            paths->resources_directory = fs::absolute(file_io::Path(options->data_directory), code);
        else if (!context->bundle_directory.empty())
            paths->resources_directory = context->bundle_directory / "Contents/Resources/data";
        else if (Has_Resources_(context->executable_directory / "data"))
            paths->resources_directory = context->executable_directory / "data";
        else if (installed_datadir != nullptr)
            paths->resources_directory = file_io::Path(installed_datadir) / "data";
        if (code || paths->resources_directory.empty() || !Has_Resources_(paths->resources_directory)) {
            *error = "Cannot find Orion2 Redone resources (data/base.zip). Reinstall the application or supply data-dir.";
            return false;
        }
        if (check_resources != nullptr && !check_resources(file_io::Text(paths->resources_directory).c_str())) {
            *error = "Cannot open Orion2 Redone's base.zip in " + file_io::Text(paths->resources_directory) + ". Reinstall the application or supply data-dir.";
            return false;
        }
        fs::path game;
        s_game_validation validation;
        bool local_game = false;
        if (!options->game_directory.empty()) {
            if (!Resolve_Game_Layout(file_io::Path(options->game_directory), &game, &validation)) {
                *error = "Invalid game-dir: " + validation.diagnostic;
                return false;
            }
            local_game = Same_(game, context->executable_directory);
            Set_Game_(paths, game, "command line", validation, false);
        } else {
            validation = Validate_Game(context->executable_directory);
            if (validation.usable) {
                local_game = true;
                Set_Game_(paths, context->executable_directory, "beside executable", validation, false);
            }
        }

        std::string mode = options->path_mode;
        if (mode == "auto") {
            const char* override_mode = SDL_getenv("ORION2RE_PATH_MODE");
            if (!options->path_mode_selected && override_mode != nullptr && override_mode[0] != '\0') mode = override_mode;
#if defined(__linux__)
            else if (const char* legacy = SDL_getenv("ORION2RE_XDG"); !options->path_mode_selected && legacy != nullptr && legacy[0] != '\0')
                mode = strcmp(legacy, "0") == 0 ? "portable" : "user";
#endif
            else {
                std::error_code ignored;
                if (fs::exists(context->executable_directory / "user-data", ignored) || fs::exists(context->executable_directory / "xdg", ignored)) mode = "user";
            }
        }
        if (mode != "auto" && mode != "portable" && mode != "user") {
            *error = "ORION2RE_PATH_MODE expects auto, portable or user.";
            return false;
        }
        paths->portable = mode == "portable" || (mode == "auto" && options->writable_directory.empty() && context->bundle_directory.empty() && local_game && Writable_(context->executable_directory));
        if (paths->portable && (!context->bundle_directory.empty() || !Writable_(context->executable_directory))) {
            *error = "Portable mode requires a writable directory outside an application bundle.";
            return false;
        }
        if (paths->portable && !options->writable_directory.empty()) {
            *error = "write-dir cannot be combined with portable mode.";
            return false;
        }
        paths->writable_directory = paths->portable ? context->executable_directory : context->user_directory;
        if (!options->writable_directory.empty()) paths->writable_directory = fs::absolute(file_io::Path(options->writable_directory), code);
        if (code || paths->writable_directory.empty()) {
            *error = "Cannot resolve the user directory. Supply write-dir; the installation will not be used for writes.";
            return false;
        }
        if (Within_(paths->writable_directory, paths->resources_directory)) {
            *error = "The writable directory must not be inside the distributed resource directory.";
            return false;
        }
        if (Within_(paths->writable_directory, context->bundle_directory)) {
            *error = "The writable directory must be outside the application bundle.";
            return false;
        }

        if (paths->game_directory.empty() && Load_Game_Location(paths->writable_directory, &game)) {
            validation = Validate_Game(game);
            if (validation.usable) Set_Game_(paths, game, "remembered", validation, false);
        }
        if (paths->game_directory.empty()) {
            auto discovery_context = *context;
            if (services != nullptr && services->collect_install_roots != nullptr) services->collect_install_roots(&discovery_context);
            for (const auto& candidate : Discover_Games(&discovery_context, Default_Game_Detectors())) {
                if (candidate.validation.profile.empty()) continue;
                Set_Game_(paths, candidate.directory, candidate.source, candidate.validation, true);
                break;
            }
        }
        if (paths->game_directory.empty()) {
            std::string message = "Orion2 Redone needs your original Master of Orion II 1.31 files. No recognized installation was found. Choose the game's app or folder.";
            if (options->no_dialog || options->print_paths || services == nullptr) {
                *error = message + " Supply game-dir to select an installation explicitly.";
                return false;
            }
            for (;;) {
                const auto picked = services->pick_game(message, &game, error);
                if (picked == PICKER_CANCELLED) {
                    *cancelled = true;
                    return false;
                }
                if (picked == PICKER_ERROR) {
                    *error += "\nSupply game-dir to select the original files without a dialog.";
                    return false;
                }
                if (Resolve_Game_Layout(game, &game, &validation)) {
                    if (validation.profile.empty() && services->confirm_unrecognized != nullptr &&
                        !services->confirm_unrecognized(validation.diagnostic + "\n\n" + file_io::Text(game) +
                            "\n\nOnly two files are fingerprinted. Use these files anyway?")) continue;
                    Set_Game_(paths, game, "user selection", validation, true);
                    break;
                }
                message = validation.diagnostic + "\nChoose another game folder or cancel to quit.";
            }
        }
        const bool colocated = paths->portable && Same_(paths->writable_directory, paths->game_directory);
        if ((!colocated && Within_(paths->writable_directory, paths->game_directory)) || Within_(paths->writable_directory, paths->legacy_cd_directory)) {
            *error = "The writable directory must not be inside the original game installation.";
            return false;
        }
        for (const char* child : {"mods", "cache"}) {
            if (!Validate_Output_(*paths, child, context->bundle_directory, colocated, false, error)) return false;
        }
        if (!paths->portable) {
            for (const char* child : {"saves", "saves/backups", "logs", "crashes"}) {
                if (!Validate_Output_(*paths, child, context->bundle_directory, colocated, false, error)) return false;
            }
        }
        return true;
    }

    bool Prepare_Writable_Directory(const s_application_paths* paths, std::string* error) {
        std::vector<fs::path> directories = {paths->writable_directory, paths->writable_directory / "cache"};
        if (!paths->portable) directories.push_back(paths->writable_directory / "saves");
        for (const auto& directory : directories) {
            std::error_code code;
            const bool created = fs::create_directories(directory, code);
            if (code) {
                *error = "Cannot create writable directory: " + file_io::Text(directory) + ": " + code.message();
                return false;
            }
#if !defined(_WIN32)
            if (created) chmod(directory.c_str(), 0700);
#else
            (void)created;
#endif
            const auto probe = directory / (".write-test-" + std::to_string(SDL_GetTicksNS()));
            FILE* file = file_io::Open(file_io::Text(probe).c_str(), "wbx");
            if (file == nullptr) {
                *error = "Directory is not writable: " + file_io::Text(directory);
                return false;
            }
            const bool closed = fclose(file) == 0;
            const bool removed = fs::remove(probe, code);
            if (!closed || !removed || code) {
                *error = "Unable to finish write probe: " + file_io::Text(probe);
                return false;
            }
        }
        return true;
    }

    bool Prepare_Portable_Output_Directory(const s_application_paths& paths,
        const std::string& subdir, fs::path* directory, std::string* error) {
        if (!Valid_Output_Subdir_(subdir)) {
            *error = "Use an empty string or a relative folder path with forward slashes, without '.' or '..' components.";
            return false;
        }
        const auto relative = file_io::Path(subdir);
        *directory = subdir.empty() ? paths.writable_directory : paths.writable_directory / relative;
        const bool colocated = Same_(paths.writable_directory, paths.game_directory);
        // The explicit data opt-in can share the local resource directory, but not an alias to it.
        const bool allow_local_resources = relative == "data" && Same_(*directory, paths.resources_directory);
        for (const char* name : {"saves", "logs", "crashes"}) {
            const auto child = subdir.empty() ? fs::path(name) : relative / name;
            if (!Validate_Output_(paths, child, {}, colocated, allow_local_resources, error)) return false;
        }
        if (!subdir.empty()) {
            std::error_code code;
            fs::create_directories(*directory, code);
            if (code) {
                *error = "Cannot create portable output directory: " + file_io::Text(*directory) + ": " + code.message();
                return false;
            }
        }
        return true;
    }
} // namespace startup
