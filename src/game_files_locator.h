#pragma once

#include <string>
#include <vector>

namespace startup {
    struct s_game_files_roots {
        std::vector<std::string> application_directories;
        std::string steam_directory;
        std::string shared_data_directory;
    };

    // Paths are UTF-8. Returned directories are absolute. missing_file may be null.
    // A selected regular file stands for the folder that holds it.
    bool Is_Game_Files_Directory(const std::string& directory, std::string* missing_file);
    bool Find_Game_Files_In(const std::string& selection, std::string* directory, std::string* missing_file);
    s_game_files_roots Default_Mac_Game_Files_Roots(const std::string& home);
    bool Discover_Game_Files(const s_game_files_roots& roots, std::string* directory);
} // namespace startup
