#pragma once

#include <filesystem>
#include <string>

namespace startup {
    bool Load_Game_Location(const std::filesystem::path& writable_directory, std::filesystem::path* game);
    bool Save_Game_Location(const std::filesystem::path& writable_directory,
        const std::filesystem::path& game,
        std::string* error);
} // namespace startup
