#pragma once

#include <string>
#include <vector>

namespace startup {
    // Candidate folders holding saves from another install, most specific first: the game
    // folder, the top level of the outermost .app containing it, and the folder holding that
    // .app. A folder counts only if it has a regular file matching SAVE*.GAM (any case).
    // Folders that are the same directory are listed once.
    std::vector<std::string> Find_Save_Import_Sources(const std::string& game_directory);

    // The player's side of the offer, kept out of this file so the flow is testable without UI.
    // offer shows the sources and returns false when it cannot be shown (nothing is remembered).
    // On true, *choice is the index of the chosen source, or -1 for Don't Copy, a closed box or Escape.
    // report tells the player about a failure or about names that were left alone.
    struct s_save_import_prompts {
        void* userdata;
        bool (*offer)(void* userdata, const std::vector<std::string>& sources, int* choice);
        void (*report)(void* userdata, const std::string& message, bool is_error);
    };

    enum e_save_import_result {
        SAVE_IMPORT_NOT_OFFERED, // already offered, saves already present, or no source
        SAVE_IMPORT_UNAVAILABLE, // the offer could not be shown; nothing remembered
        SAVE_IMPORT_DECLINED,    // remembered
        SAVE_IMPORT_IMPORTED,    // remembered
        SAVE_IMPORT_FAILED       // reported; nothing left behind; asks again next time
    };

    // Offers once to copy SAVE*.GAM files into data_directory. Sources are only read. A file
    // already in data_directory is never replaced, and on any failure only files this call
    // created are removed. Both directories are UTF-8 paths ending in a separator and may be
    // the same folder. The marker <config_directory>save-import-offered records a decision.
    e_save_import_result Offer_Save_Import(const std::string& config_directory, const std::string& data_directory,
                                           const std::string& game_directory, const s_save_import_prompts* prompts);

    // SDL message boxes for the offer and the report.
    extern const s_save_import_prompts g_sdl_save_import_prompts;
} // namespace startup
