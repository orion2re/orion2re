#include "pch.h"

#include "game/save_load_smoke.h"

#if defined(ORION2RE_DEBUG_BUILD)
#include <filesystem>

#include "game/config_refresh.h"

namespace save_load_smoke {
    namespace {
        std::string workspace;
        bool loading;
        int exit_status = EXIT_FAILURE;

        bool New_Game_And_Save_(game::s_game& owner) {
            // Use the normal new-game initializer without interactive race selection.
            owner.world.players = player_roster::Make_Roster();
            RUSS::all_ai_game = 1;
            MOX::game_type = 0;
            MOX::settings.game_difficulty = GAME_DIFFICULTY_HARD;
            MOX::settings.galaxy_size = GALAXY_SIZE_LARGE;
            MOX::settings.galaxy_age = GALAXY_AGE_AVERAGE;
            MOX::settings.number_of_players = MAX_PLAYERS;
            MOX::settings.strategic_combat_flag = 1;
            MOX::settings.starting_civilization_level = STARTING_CIVILIZATION_LEVEL_AVERAGE;
            if (!INITGAME::Init_New_Game(owner, MOX::settings.game_difficulty,
                    MOX::settings.galaxy_size, MOX::settings.galaxy_age,
                    MOX::settings.number_of_players, MOX::settings.strategic_combat_flag,
                    MOX::settings.starting_civilization_level)) {
                SDL_LogError(SDL_LOG_CATEGORY_APPLICATION, "save-load smoke: new game failed");
                return false;
            }
            auto& description = MOX::save_game_description[0].description;
            strlcpy(description, "Save/load smoke", sizeof(description));
            return FILEDEF::Save_Game(owner, 0);
        }

        bool Load_Game_(game::s_game& owner) {
            KEN::Ken_Init();
            MOX::current_screen = SCREEN_MAIN_MENU;
            std::string warning;
            if (!FILEDEF::Load_Game(owner, 0, &warning)) return false;
            if (!warning.empty()) {
                SDL_LogError(SDL_LOG_CATEGORY_APPLICATION, "save-load smoke: %s", warning.c_str());
                return false;
            }
            CONFIG_REFRESH::Reload_Resources_Between_Screens(owner.world);
            return MOX::game_type == 0 && owner.world.player_count == MAX_PLAYERS &&
                strcmp(MOX::save_game_description[0].description, "Save/load smoke") == 0;
        }
    } // namespace

    bool Prepare(const startup::s_startup_options* options, std::string* error) {
        if (options->save_load_smoke.empty()) return true;
        const auto& path = options->save_load_smoke;
        std::error_code code;
        const auto directory = std::filesystem::absolute(
            std::filesystem::path(std::u8string(path.begin(), path.end())), code);
        if (code || !std::filesystem::is_directory(directory, code) ||
            (options->data_directory.empty() && !std::filesystem::is_directory(directory / "data", code))) {
            *error = "save-load smoke requires a workspace (containing data/ unless data-dir is supplied): " + path;
            return false;
        }
        if (!options->data_directory.empty() && options->writable_directory.empty()) {
            *error = "save-load smoke with data-dir requires write-dir to isolate user files";
            return false;
        }
        const auto utf8 = directory.u8string();
        workspace.assign(utf8.begin(), utf8.end());
        workspace += '/';
        loading = options->load_save == 1;
        return true;
    }

    bool Is_Enabled() { return !workspace.empty(); }
    const char* Workspace() { return workspace.c_str(); }
    int Exit_Status() { return exit_status; }

    bool Enter_Workspace(std::string* error) {
        std::error_code code;
        std::filesystem::current_path(std::filesystem::path(
            std::u8string(workspace.begin(), workspace.end())), code);
        if (code) {
            *error = "cannot enter save-load smoke workspace: " + code.message();
            return false;
        }
        Clear_Directory_Indexes();
        return true;
    }

    void Run(game::s_game& owner) {
        const bool have_save = File_Exists("SAVE1.GAM");
        if (have_save != loading) {
            SDL_LogError(SDL_LOG_CATEGORY_APPLICATION, "save-load smoke: %s",
                loading ? "SAVE1.GAM is missing" : "refusing to overwrite SAVE1.GAM");
            return;
        }
        if (!(loading ? Load_Game_(owner) : New_Game_And_Save_(owner))) {
            SDL_LogError(SDL_LOG_CATEGORY_APPLICATION, "save-load smoke: %s failed", loading ? "load" : "new game/save");
            return;
        }
        exit_status = EXIT_SUCCESS;
    }
} // namespace save_load_smoke
#endif
