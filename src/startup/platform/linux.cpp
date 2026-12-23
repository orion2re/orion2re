#include "pch.h"

#include "startup/platform_services.h"
#include "game/file_io.h"

#include <pwd.h>
#include <unistd.h>
#include <mutex>

namespace startup {
    namespace {
        namespace fs = std::filesystem;

        bool Get_Context_(s_platform_context* context, std::string* error) {
            *context = {};
            std::error_code code;
            context->executable_directory = fs::canonical("/proc/self/exe", code).parent_path();
            if (code) {
                *error = "Cannot resolve executable: " + code.message();
                return false;
            }
            const char* home = SDL_getenv("HOME");
            if (home != nullptr && file_io::Path(home).is_absolute())
                context->home = file_io::Path(home);
            else if (const auto* account = getpwuid(getuid()); account != nullptr && account->pw_dir != nullptr && file_io::Path(account->pw_dir).is_absolute())
                context->home = file_io::Path(account->pw_dir);
            const char* data_home = SDL_getenv("XDG_DATA_HOME");
            if (data_home != nullptr && file_io::Path(data_home).is_absolute())
                context->user_directory = file_io::Path(data_home) / "orion2re";
            else if (!context->home.empty())
                context->user_directory = context->home / ".local/share/orion2re";
            if (!context->home.empty()) {
                for (const char* path : {".local/share/Steam", ".steam/steam", ".steam/root", ".var/app/com.valvesoftware.Steam/.local/share/Steam"}) context->steam_roots.push_back(context->home / path);
                for (const char* path : {"GOG Games", "Games", ".wine/drive_c/GOG Games"}) context->game_roots.push_back({context->home / path, "GOG/Wine"});
            }
            if (data_home != nullptr && file_io::Path(data_home).is_absolute()) context->steam_roots.insert(context->steam_roots.begin(), file_io::Path(data_home) / "Steam");
            if (!context->user_directory.empty()) context->game_roots.insert(context->game_roots.begin(), {context->user_directory / "game", "user game directory"});
            const char* data_dirs = SDL_getenv("XDG_DATA_DIRS");
            const std::string dirs = data_dirs != nullptr && *data_dirs != '\0' ? data_dirs : "/usr/local/share:/usr/share";
            size_t start = 0;
            while (start < dirs.size()) {
                const size_t end = dirs.find(':', start);
                const auto entry = file_io::Path(dirs.substr(start, end == std::string::npos ? end : end - start));
                if (entry.is_absolute()) context->game_roots.push_back({entry / "orion2re/game", "system game directory"});
                if (end == std::string::npos) break;
                start = end + 1;
            }
            return true;
        }

        struct s_dialog_state {
            std::mutex mutex;
            bool done = false;
            e_picker_result result = PICKER_ERROR;
            std::string selection;
            std::string error;
        };

        void SDLCALL Dialog_Result_(void* userdata, const char* const* files, int) {
            auto* state = static_cast<s_dialog_state*>(userdata);
            const std::lock_guard<std::mutex> lock(state->mutex);
            state->result = files == nullptr ? PICKER_ERROR : files[0] == nullptr ? PICKER_CANCELLED
                                                                                  : PICKER_SELECTED;
            if (files != nullptr && files[0] != nullptr) state->selection = files[0];
            if (files == nullptr) state->error = SDL_GetError();
            state->done = true;
        }

        e_picker_result Pick_Game_(const std::string& message, fs::path* selection, std::string* error) {
            const bool initialize = (SDL_WasInit(SDL_INIT_VIDEO) & SDL_INIT_VIDEO) == 0;
            if (initialize && !SDL_InitSubSystem(SDL_INIT_VIDEO)) {
                *error = SDL_GetError();
                return PICKER_ERROR;
            }
            if (!SDL_ShowSimpleMessageBox(SDL_MESSAGEBOX_INFORMATION, "Orion2 Redone", message.c_str(), nullptr)) {
                *error = SDL_GetError();
                if (initialize) SDL_QuitSubSystem(SDL_INIT_VIDEO);
                return PICKER_ERROR;
            }
            // The native callback may arrive on another thread after a quit event.
            // Keep its state alive until process exit in that case.
            static auto* state = new s_dialog_state;
            {
                const std::lock_guard<std::mutex> lock(state->mutex);
                state->done = false;
                state->selection.clear();
                state->error.clear();
            }
            SDL_ShowOpenFolderDialog(Dialog_Result_, state, nullptr, nullptr, false);
            for (;;) {
                {
                    const std::lock_guard<std::mutex> lock(state->mutex);
                    if (state->done) break;
                }
                SDL_Event event;
                if (SDL_WaitEventTimeout(&event, 10) && event.type == SDL_EVENT_QUIT) return PICKER_CANCELLED;
            }
            *selection = file_io::Path(state->selection);
            *error = state->error;
            if (initialize) SDL_QuitSubSystem(SDL_INIT_VIDEO);
            return state->result;
        }
    } // namespace

    const s_platform_services* Native_Platform_Services() {
        static const s_platform_services services = {Get_Context_, Pick_Game_, Confirm_Unrecognized_Game};
        return &services;
    }
} // namespace startup
