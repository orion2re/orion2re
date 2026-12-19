#include "pch.h"

#include <filesystem>
#if defined(__APPLE__)
#include <mach-o/dyld.h>
#include <limits.h>
#endif

#include "startup_directory.h"

namespace startup {
    bool Resolve_Game_Asset_Directory(const std::string& path, std::string* directory, std::string* error) {
        if (directory == nullptr || error == nullptr) return false;
        directory->clear();
        error->clear();
        if (path.empty()) return true;
        std::error_code code;
        const auto absolute = std::filesystem::absolute(std::filesystem::path(std::u8string(path.begin(), path.end())), code);
        if (code || !std::filesystem::is_directory(absolute, code)) {
            *error = "game-dir is not an accessible directory: " + path;
            return false;
        }
        const auto utf8 = absolute.u8string();
        directory->assign(utf8.begin(), utf8.end());
        return true;
    }

#if defined(__APPLE__)
    static bool Resolve_Executable_Path_(std::string* path, std::string* error) {
        char executable_path[PATH_MAX];
        uint32_t executable_path_size = sizeof(executable_path);
        char resolved_path[PATH_MAX];
        if (_NSGetExecutablePath(executable_path, &executable_path_size) != 0) {
            *error = "unable to resolve executable path: path is too long";
            return false;
        }
        if (realpath(executable_path, resolved_path) == nullptr) {
            *error = std::string("unable to resolve executable path: ") + strerror(errno);
            return false;
        }
        *path = resolved_path;
        return true;
    }
#endif

    bool Find_Standalone_Resources(const std::string& executable_path, std::string* resources_directory) {
        if (resources_directory == nullptr) return false;
        resources_directory->clear();
        const std::filesystem::path executable(std::u8string(executable_path.begin(), executable_path.end()));
        const std::filesystem::path macos = executable.parent_path();
        const std::filesystem::path contents = macos.parent_path();
        const std::filesystem::path bundle = contents.parent_path();
        if (macos.filename() != "MacOS" || contents.filename() != "Contents" || bundle.extension() != ".app" ||
            bundle.stem().empty()) {
            return false;
        }
        const std::filesystem::path resources = contents / "Resources";
        std::error_code error;
        if (!std::filesystem::is_regular_file(resources / "data" / "base.zip", error)) return false;
        const auto utf8 = resources.u8string();
        resources_directory->assign(utf8.begin(), utf8.end());
        *resources_directory += '/';
        return true;
    }

    bool Get_Standalone_Resources(std::string* resources_directory) {
#if defined(__APPLE__)
        std::string path;
        std::string error;
        return Resolve_Executable_Path_(&path, &error) && Find_Standalone_Resources(path, resources_directory);
#else
        if (resources_directory != nullptr) resources_directory->clear();
        return false;
#endif
    }

    bool Set_Working_Directory(const std::string& path, std::string* error) {
        if (error == nullptr) return false;
        std::error_code change_error;
        std::filesystem::current_path(std::filesystem::path(std::u8string(path.begin(), path.end())), change_error);
        if (change_error) {
            *error = "unable to set working directory to '" + path + "': " + change_error.message();
            return false;
        }
        // Listings kept for relative paths belong to the previous directory.
        Clear_Directory_Indexes();
        return true;
    }

    bool Set_Game_Directory(std::string* directory, std::string* error) {
        if (directory == nullptr || error == nullptr) {
            return false;
        }
        directory->clear();
        error->clear();

#if defined(__APPLE__)
        // Packaged apps symlink to the executable beside the original game data.
        std::string base_path;
        if (!Resolve_Executable_Path_(&base_path, error)) return false;
        const size_t filename = base_path.rfind('/');
        if (filename == std::string::npos) {
            *error = "executable path has no directory: '" + base_path + "'";
            return false;
        }
        base_path.resize(filename + 1);
#else
        const char* sdl_base_path = SDL_GetBasePath();
        if (sdl_base_path == nullptr || sdl_base_path[0] == '\0') {
            *error = std::string("unable to resolve game directory: ") + SDL_GetError();
            return false;
        }
        const std::string base_path = sdl_base_path;
#endif

        if (!Set_Working_Directory(base_path, error)) return false;
        *directory = base_path;
        return true;
    }
    bool Resolve_Data_Directory(const std::string& game_directory, const char* installed_datadir, std::string* directory) {
        if (directory == nullptr) {
            return false;
        }
        const auto has_packaged_data = [](const std::string& root) {
            if (root.empty()) return false;
            std::error_code error;
            return std::filesystem::is_regular_file(
                std::filesystem::path(std::u8string(root.begin(), root.end())) / "data" / "base.zip", error);
        };

        // Never discover a runtime tree through HOME or XDG: user config and
        // mods have their own layers, and portable mode must remain isolated.
        *directory = game_directory;
        if (!has_packaged_data(game_directory) && installed_datadir != nullptr && has_packaged_data(installed_datadir)) {
            *directory = installed_datadir;
        }
        return true;
    }
} // namespace startup
