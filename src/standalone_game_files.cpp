#include "pch.h"

#include <filesystem>
#include <fstream>
#include <iterator>

#include "standalone_game_files.h"
#include "utf8_path.h"

namespace startup {
    namespace {
        namespace fs = std::filesystem;

        constexpr const char* k_game_folder_file = "game-folder.txt";
        constexpr size_t k_max_game_folder_size = 4096;

        constexpr const char* k_explanation =
            "Orion2 Redone needs the original Master of Orion 2 (version 1.31) files. "
            "It could not find a GOG or Steam install. Please choose the game's app or its folder.";

        std::string Problem_Message_(const std::string& missing_file) {
            if (missing_file == "PATCH13.LBX") {
                return "That folder has Master of Orion 2 but not the 1.31 patch (PATCH13.LBX is missing). "
                       "Orion2 Redone needs version 1.31. Please choose the app or folder of a patched game.";
            }
            return missing_file + " was not found there. Please choose the game's own app or folder.";
        }
    } // namespace

    bool Load_Game_Folder(const std::string& config_directory, std::string* directory) {
        std::ifstream input(Utf8_To_Path(config_directory + k_game_folder_file), std::ios::binary);
        if (!input.good()) return false;
        std::string text;
        text.reserve(k_max_game_folder_size + 2);
        char buffer[512];
        while (input.read(buffer, sizeof(buffer)) || input.gcount() > 0) {
            text.append(buffer, static_cast<size_t>(input.gcount()));
            if (text.size() > k_max_game_folder_size + 1) return false;
        }
        if (!text.empty() && text.back() == '\n') text.pop_back();
        if (text.empty() || text.size() > k_max_game_folder_size || !Utf8_To_Path(text).is_absolute() ||
            text.find_first_of("\r\n") != std::string::npos) {
            return false;
        }
        *directory = text;
        return true;
    }

    bool Save_Game_Folder(const std::string& config_directory, const std::string& directory, std::string* error) {
        const fs::path final_path = Utf8_To_Path(config_directory + k_game_folder_file);
        const fs::path temp_path = Utf8_To_Path(config_directory + k_game_folder_file + ".tmp");
        {
            std::ofstream output(temp_path, std::ios::binary | std::ios::trunc);
            if (!output.is_open()) {
                if (error != nullptr) *error = "unable to write " + Path_To_Utf8(temp_path);
                return false;
            }
            output << directory << '\n';
            output.flush();
            output.close();
            if (output.fail()) {
                std::error_code ignored;
                fs::remove(temp_path, ignored);
                if (error != nullptr) *error = "unable to write " + Path_To_Utf8(temp_path);
                return false;
            }
        }
        std::error_code rename_error;
        fs::rename(temp_path, final_path, rename_error);
        if (rename_error) {
            std::error_code ignored;
            fs::remove(temp_path, ignored);
            if (error != nullptr) *error = "unable to replace " + Path_To_Utf8(final_path) + ": " + rename_error.message();
            return false;
        }
        return true;
    }

    bool Resolve_Standalone_Game_Files(const std::string& config_directory, const s_game_files_roots& roots,
                                       std::string* directory, bool* remembered) {
        std::string found;
        if (Load_Game_Folder(config_directory, &found) && Is_Game_Files_Directory(found, nullptr)) {
            *directory = found;
            if (remembered != nullptr) *remembered = true;
            return true;
        }
        if (remembered != nullptr) *remembered = false;
        if (!Discover_Game_Files(roots, &found)) return false;
        std::string save_error;
        if (!Save_Game_Folder(config_directory, found, &save_error)) {
            SDL_LogWarn(SDL_LOG_CATEGORY_APPLICATION, "game files: unable to remember '%s': %s", found.c_str(), save_error.c_str());
        }
        *directory = found;
        return true;
    }

    bool Choose_Standalone_Game_Files(const std::string& config_directory, const s_game_files_prompts* prompts,
                                      std::string* directory) {
        std::string message = k_explanation;
        for (;;) {
            std::string selection;
            if (!prompts->ask_to_choose(prompts->userdata, message)) {
                SDL_LogInfo(SDL_LOG_CATEGORY_APPLICATION, "game files: the player quit at the explanation");
                return false;
            }
            if (!prompts->choose(prompts->userdata, &selection)) {
                SDL_LogInfo(SDL_LOG_CATEGORY_APPLICATION, "game files: the player cancelled the file window");
                return false;
            }
            std::string found;
            std::string missing_file;
            if (Find_Game_Files_In(selection, &found, &missing_file)) {
                std::string save_error;
                if (!Save_Game_Folder(config_directory, found, &save_error)) {
                    SDL_LogWarn(SDL_LOG_CATEGORY_APPLICATION, "game files: unable to remember '%s': %s", found.c_str(), save_error.c_str());
                }
                *directory = found;
                return true;
            }
            SDL_LogInfo(SDL_LOG_CATEGORY_APPLICATION, "game files: rejected '%s': %s was not found", selection.c_str(),
                        missing_file.c_str());
            message = Problem_Message_(missing_file);
        }
    }
} // namespace startup
