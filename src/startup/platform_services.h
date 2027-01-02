#pragma once

#include <filesystem>
#include <string>
#include <vector>

namespace startup {
    struct s_install_root {
        std::filesystem::path path;
        std::string source;
    };

    struct s_platform_context {
        std::filesystem::path executable_directory;
        std::filesystem::path bundle_directory;
        std::filesystem::path home;
        std::filesystem::path user_directory;
        std::vector<std::filesystem::path> steam_roots;
        std::vector<s_install_root> game_roots;
    };

    enum e_picker_result {
        PICKER_SELECTED,
        PICKER_CANCELLED,
        PICKER_ERROR,
    };

    // One statically selected implementation; native types never cross this boundary.
    struct s_platform_services {
        bool (*get_context)(s_platform_context* context, std::string* error);
        e_picker_result (*pick_game)(const std::string& message,
            std::filesystem::path* selection,
            std::string* error);
        bool (*confirm_unrecognized)(const std::string& message) = nullptr;
        // Called only when startup needs automatic game discovery.
        void (*collect_install_roots)(s_platform_context* context) = nullptr;
    };

    const s_platform_services* Native_Platform_Services();
    bool Confirm_Unrecognized_Game(const std::string& message);
} // namespace startup
