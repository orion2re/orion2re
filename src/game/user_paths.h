#pragma once

#include <stddef.h>
#include <string>
#include <vector>

namespace user_paths {
    enum e_user_directory {
        USER_DIRECTORY_CONFIG,
        USER_DIRECTORY_DATA,
        USER_DIRECTORY_STATE,
        USER_DIRECTORY_CACHE,
        USER_DIRECTORY_COUNT,
    };

#if defined(__linux__)
    inline constexpr bool PLATFORM_USES_XDG = true;
#else
    inline constexpr bool PLATFORM_USES_XDG = false;
#endif

    inline constexpr const char XDG_MARKER_NAME[] = "xdg";

    // Directory arguments must end with a separator. The explicit platform flag
    // lets tests exercise XDG resolution without changing non-Linux startup.
    bool Init(const char* executable_directory, bool platform_uses_xdg, const char* installed_data_directory = nullptr);
    // Standalone macOS app: Library folders for the user, resources_directory
    // (the bundle's Contents/Resources/, with trailing separator) for
    // installation files. Ignores XDG variables, the marker and writability.
    bool Init_Mac_Application(const char* resources_directory);
    // The user's home folder without a trailing separator, from an absolute HOME or the
    // account database. Needs no Init.
    bool Find_Home_Directory(std::string* home);
    void Shutdown();
    bool Is_Enabled();

    // Directory with a trailing '/', or "" when disabled.
    const char* Get_Directory(e_user_directory directory);
    std::string Save_Backup_Directory();
    const std::vector<std::string>& Get_Game_Asset_Directories();
    // Appends a folder that is searched read-only for installation files such as
    // LANGUAGE.INI and ORIONCD.INI, after the existing entries. Only meaningful
    // while user paths are enabled; returns false otherwise. A repeat is not added.
    bool Add_Game_Asset_Directory(const std::string& directory);

    // Isolate legacy user files for a noninteractive run; installation files
    // and asset search paths remain unchanged. Empty restores normal routing.
    void Set_Session_Directory(const std::string& directory);

    // Only recognized bare legacy names and DOS save patterns are redirected.
    // Explicit paths and all paths in portable mode are left alone.
    // An insufficient output buffer yields an empty path and ENAMETOOLONG, but
    // still reports redirected so callers cannot fall back to the installation.
    bool Redirect_Legacy_Path(const char* path, bool writing, char* output_path, size_t output_path_size);
} // namespace user_paths
