#pragma once

#include <string>

#include "game_files_locator.h"

namespace startup {
    // The remembered folder is one absolute UTF-8 path in <config_directory>game-folder.txt.
    // A missing, empty, oversized, multi-line or relative-path file is "nothing remembered".
    bool Load_Game_Folder(const std::string& config_directory, std::string* directory);
    bool Save_Game_Folder(const std::string& config_directory, const std::string& directory, std::string* error);

    // Uses the remembered folder while it still passes Is_Game_Files_Directory, else
    // discovers one and remembers it. A stale remembered folder is left in place, and a
    // failed save does not fail the lookup. remembered may be null.
    bool Resolve_Standalone_Game_Files(const std::string& config_directory, const s_game_files_roots& roots,
                                       std::string* directory, bool* remembered);
} // namespace startup
