#pragma once

#include <filesystem>
#include <string>

#include "startup/platform_services.h"
#include "startup_options.h"

namespace startup {
    inline char portable_output_subdir[256] = "";

    struct s_application_paths {
        std::filesystem::path resources_directory;
        std::filesystem::path game_directory;
        std::filesystem::path writable_directory;
        std::filesystem::path legacy_cd_directory;
        bool portable = false;
        bool remember_game = false;
        std::string game_source;
        std::string diagnostic;
    };

    using t_resource_check = bool (*)(const char* resources_path);

    // Resolution creates nothing and never changes cwd. Cancel is distinct from failure.
    bool Resolve_Application_Paths(const s_startup_options* options,
        const s_platform_context* context,
        const char* installed_datadir,
        const s_platform_services* services,
        s_application_paths* paths,
        bool* cancelled,
        std::string* error,
        t_resource_check check_resources = nullptr);
    bool Prepare_Writable_Directory(const s_application_paths* paths, std::string* error);
    // Resolve and prepare the portable diagnostics/backup root after loading config.
    bool Prepare_Portable_Output_Directory(const s_application_paths& paths,
        const std::string& subdir, std::filesystem::path* directory, std::string* error);
} // namespace startup
