#include "pch.h"

#include <SDL3/SDL_main.h>
#if defined(ORION2RE_ASAN_BUILD)
#include <sanitizer/common_interface_defs.h>
#endif

#include "config/config_loader.h"
#include "game/save_load_smoke.h"
#include "game/user_paths.h"
#include "game/turn_oracle.h"
#include "lua/lua_mod_runtime.h"
#if defined(__APPLE__)
#include "mac_game_files_picker.h"
#endif
#include "standalone_game_files.h"
#include "standalone_save_import.h"
#include "startup_directory.h"
#include "startup_options.h"

#if defined(_WIN32)
#include <io.h>
#include <process.h>
#include "windows_crash_dump.h"
#else
#include <unistd.h>
#endif

static FILE* _game_log_file;
static SDL_LogOutputFunction _console_log_output;
static void* _console_log_userdata;

static void SDLCALL Show_Lua_Message_(void* data) {
    const auto* text = static_cast<const char*>(data);
    if (!Show_Message_Box(platform::g_main_window, text, "Orion2 Redone - Lua mod")) {
        SDL_LogWarn(SDL_LOG_CATEGORY_APPLICATION, "Unable to show Lua dialog: %s", SDL_GetError());
    }
}

static void Lua_Output_(const char* package_id, const char* text, bool dialog) {
    SDL_Log("lua[%s]: %s", package_id, text);
    if (!dialog || platform::g_main_window == nullptr || MOX::game_type == 2 || MOX::game_type == 3) {
        return;
    }
#if defined(ORION2RE_DEBUG_BUILD)
    if (turn_oracle::Is_Enabled() || save_load_smoke::Is_Enabled()) return;
#endif
    // Repeated events (e.g. planet.generated) must not trap the player in dialogs.
    static Uint64 next_dialog = 0;
    if (SDL_GetTicks() < next_dialog) return;
    char message[1200];
    SDL_snprintf(message, sizeof(message), "Mod: %s\n\n%s", package_id, text);
    if (!SDL_RunOnMainThread(Show_Lua_Message_, message, true)) {
        SDL_LogWarn(SDL_LOG_CATEGORY_APPLICATION, "Unable to dispatch Lua dialog: %s", SDL_GetError());
    }
    next_dialog = SDL_GetTicks() + 1000;
}

static const char* Log_Priority_Name_(SDL_LogPriority priority) {
    switch (priority) {
        case SDL_LOG_PRIORITY_TRACE: return "TRACE";
        case SDL_LOG_PRIORITY_VERBOSE: return "VERBOSE";
        case SDL_LOG_PRIORITY_DEBUG: return "DEBUG";
        case SDL_LOG_PRIORITY_INFO: return "INFO";
        case SDL_LOG_PRIORITY_WARN: return "WARN";
        case SDL_LOG_PRIORITY_ERROR: return "ERROR";
        case SDL_LOG_PRIORITY_CRITICAL: return "CRITICAL";
        default: return "UNKNOWN";
    }
}

static void SDLCALL Game_Log_Output_(void* userdata, int category, SDL_LogPriority priority, const char* message) {
    if (_console_log_output != nullptr) {
        _console_log_output(_console_log_userdata, category, priority, message);
    }

    FILE* log_file = static_cast<FILE*>(userdata);
    if (log_file != nullptr) {
        fprintf(log_file, "%s: %s\n", Log_Priority_Name_(priority), message);
        fflush(log_file);
    }
}

static const char* Logs_Parent_Path_() {
#if defined(ORION2RE_DEBUG_BUILD)
    if (save_load_smoke::Is_Enabled()) return save_load_smoke::Workspace();
#endif
    return user_paths::Is_Enabled() ? user_paths::Get_Directory(user_paths::USER_DIRECTORY_STATE) : SDL_GetBasePath();
}

static void Configure_Game_Log_() {
    const char* base_path = Logs_Parent_Path_();
    const std::string logs_path = std::string(base_path != nullptr ? base_path : "") + "logs";
    if (!SDL_CreateDirectory(logs_path.c_str())) {
        SDL_LogWarn(SDL_LOG_CATEGORY_APPLICATION, "unable to create log directory '%s': %s", logs_path.c_str(), SDL_GetError());
        return;
    }

#if defined(_WIN32)
    const int process_id = _getpid();
    const char path_separator = '\\';
#else
    const int process_id = getpid();
    const char path_separator = '/';
#endif

    const std::string log_file_path = logs_path + path_separator + "game." + std::to_string(process_id) + ".log";
    _game_log_file = fopen(log_file_path.c_str(), "w");
    if (_game_log_file == nullptr) {
        SDL_LogWarn(SDL_LOG_CATEGORY_APPLICATION, "unable to open log file '%s': %s", log_file_path.c_str(), strerror(errno));
        return;
    }
    SDL_GetLogOutputFunction(&_console_log_output, &_console_log_userdata);
    SDL_SetLogOutputFunction(Game_Log_Output_, _game_log_file);
}

static void Shutdown_Game_Log_() {
    if (_game_log_file == nullptr) {
        return;
    }

    SDL_SetLogOutputFunction(_console_log_output, _console_log_userdata);
    fclose(_game_log_file);
    _game_log_file = nullptr;
}

#if defined(ORION2RE_ASAN_BUILD)
extern "C" const char* __asan_default_options() {
    return "disable_coredump=1";
}

#if defined(__linux__)
extern "C" const char* __lsan_default_suppressions() {
    // Work around SDL error-buffer TLS leaks on PulseAudio-owned discovery threads.
    return "leak:AddPulseAudioDevice\n";
}
#endif

static void Configure_Sanitizer_Runtime_() {
    const char* base_path = Logs_Parent_Path_();
    if (base_path == nullptr) {
        SDL_LogError(SDL_LOG_CATEGORY_APPLICATION, "ASAN: unable to resolve game directory: %s", SDL_GetError());
        return;
    }

    char* logs_path = nullptr;
    if (SDL_asprintf(&logs_path, "%slogs", base_path) < 0) {
        SDL_LogError(SDL_LOG_CATEGORY_APPLICATION, "ASAN: unable to allocate logs path");
        return;
    }
    if (!SDL_CreateDirectory(logs_path)) {
        SDL_LogError(SDL_LOG_CATEGORY_APPLICATION, "ASAN: unable to create '%s': %s", logs_path, SDL_GetError());
        SDL_free(logs_path);
        return;
    }

    char* report_path = nullptr;
    if (SDL_asprintf(&report_path, "%s/asan", logs_path) >= 0) {
        // Set the runtime path directly; environment options were read before main.
        __sanitizer_set_report_path(report_path);
        SDL_free(report_path);
    } else {
        SDL_LogError(SDL_LOG_CATEGORY_APPLICATION, "ASAN: unable to allocate report path");
    }

#if defined(_WIN32)
    const int process_id = _getpid();
#else
    const int process_id = getpid();
#endif
    char* stderr_path = nullptr;
    if (SDL_asprintf(&stderr_path, "%s/sanitizer-stderr.%d.log", logs_path, process_id) >= 0) {
        // GCC's separate UBSan runtime does not use ASan's report path. Redirect
        // the descriptor too, since sanitizer diagnostics bypass C stdio.
        FILE* stderr_log = fopen(stderr_path, "a");
        if (stderr_log != nullptr) {
            fflush(stderr);
#if defined(_WIN32)
            const int result = _dup2(_fileno(stderr_log), _fileno(stderr));
#else
            const int result = dup2(fileno(stderr_log), STDERR_FILENO);
#endif
            if (result < 0) {
                SDL_LogError(SDL_LOG_CATEGORY_APPLICATION, "Sanitizers: unable to redirect stderr to '%s': %s", stderr_path, strerror(errno));
            }
            fclose(stderr_log);
        } else {
            SDL_LogError(SDL_LOG_CATEGORY_APPLICATION, "Sanitizers: unable to open '%s': %s", stderr_path, strerror(errno));
        }
        SDL_free(stderr_path);
    } else {
        SDL_LogError(SDL_LOG_CATEGORY_APPLICATION, "Sanitizers: unable to allocate stderr path");
    }
    SDL_free(logs_path);
}
#endif

int main(int argc, char** argv) {
#if defined(_WIN32) && !defined(ORION2RE_ASAN_BUILD)
    const bool crash_handler_installed = crash_dump::Install_Windows_Handler();
#endif
    startup::s_startup_options startup_options;
    std::string startup_error;
    const bool startup_options_valid = startup::Parse_Startup_Options(argc, argv, &startup_options, &startup_error);
#if defined(ORION2RE_DEBUG_BUILD)
    if (startup_options_valid && !save_load_smoke::Prepare(&startup_options, &startup_error)) {
        fprintf(stderr, "%s\n", startup_error.c_str());
        return EXIT_FAILURE;
    }
    const bool logging_enabled = true;
#else
    const bool logging_enabled = startup_options_valid && startup_options.log_requested;
#endif
    if (!logging_enabled) {
        SDL_SetLogOutputFunction(nullptr, nullptr);
    }

#if defined(ORION2RE_DATADIR)
    const char* installed_datadir = ORION2RE_DATADIR;
#else
    const char* installed_datadir = nullptr;
#endif
    // Standalone app: everything it writes lives in the user's Library folders,
    // never in the bundle, so this is decided before any path is used.
    std::string standalone_resources;
    bool standalone_app = false;
#if defined(ORION2RE_DEBUG_BUILD)
    if (!save_load_smoke::Is_Enabled())
#endif
    {
        standalone_app = startup::Get_Standalone_Resources(&standalone_resources);
        if (standalone_app) {
            if (!user_paths::Init_Mac_Application(standalone_resources.c_str())) {
                Show_Message_Box(nullptr, "Unable to create the Orion2 Redone folders in your Library.", "Orion2 Redone", true);
                return EXIT_FAILURE;
            }
        } else {
            user_paths::Init(SDL_GetBasePath(), user_paths::PLATFORM_USES_XDG, installed_datadir);
        }
    }
    if (logging_enabled) {
        Configure_Game_Log_();
    }
#if defined(_WIN32) && !defined(ORION2RE_ASAN_BUILD)
    if (!crash_handler_installed) {
        SDL_LogWarn(SDL_LOG_CATEGORY_APPLICATION, "unable to initialize Windows crash dumps");
    }
#endif

#if defined(ORION2RE_ASAN_BUILD)
    Configure_Sanitizer_Runtime_();
#endif

    if (!startup_options_valid) {
        SDL_LogCritical(SDL_LOG_CATEGORY_APPLICATION, "main: %s", startup_error.c_str());
        Show_Message_Box(nullptr, startup_error.c_str(), "Orion2 Redone", true);
        Shutdown_Game_Log_();
        return EXIT_FAILURE;
    }
    MOX2::skip_intro = startup_options.skip_intro ? 1 : 0;
    MOX::cmd_line_seed = startup_options.seed;
    MAINMENU::autoload_save_slot = static_cast<int16_t>(startup_options.load_save - 1);

    std::string original_game_directory;
    if (!startup::Resolve_Game_Asset_Directory(startup_options.game_directory, &original_game_directory, &startup_error)) {
        SDL_LogError(SDL_LOG_CATEGORY_APPLICATION, "main: %s", startup_error.c_str());
        printf("%s\n", startup_error.c_str());
        Shutdown_Game_Log_();
        return EXIT_FAILURE;
    }
    if (standalone_app && original_game_directory.empty()) {
        // Never remembered when --game-dir was given, so this only runs without it.
        std::string home;
        bool remembered = false;
        // Init_Mac_Application already needed a home, so this lookup does not fail here.
        user_paths::Find_Home_Directory(&home);
        const startup::s_game_files_roots roots = startup::Default_Mac_Game_Files_Roots(home);
        if (startup::Resolve_Standalone_Game_Files(user_paths::Get_Directory(user_paths::USER_DIRECTORY_CONFIG),
                                                   roots, &original_game_directory, &remembered)) {
            SDL_LogInfo(SDL_LOG_CATEGORY_APPLICATION, "game files from %s: %s",
                        remembered ? "memory" : "discovery", original_game_directory.c_str());
        } else {
#if defined(__APPLE__)
            // Runs before the working directory change, vfs::Init and SDL video; the panel
            // needs none of them. Quit or Cancel is the player's choice, not a failure.
            const startup::s_game_files_prompts prompts = {
                nullptr,
                [](void*, const std::string& message) { return mac_picker::Ask_To_Choose_Game_Files(message); },
                [](void*, std::string* selection) { return mac_picker::Choose_Game_Files(selection); },
            };
            if (!startup::Choose_Standalone_Game_Files(user_paths::Get_Directory(user_paths::USER_DIRECTORY_CONFIG),
                                                       &prompts, &original_game_directory)) {
                SDL_LogInfo(SDL_LOG_CATEGORY_APPLICATION, "game files: no folder chosen; exiting");
                Shutdown_Game_Log_();
                user_paths::Shutdown();
                return EXIT_SUCCESS;
            }
            SDL_LogInfo(SDL_LOG_CATEGORY_APPLICATION, "game files from choice: %s", original_game_directory.c_str());
#else
            SDL_LogError(SDL_LOG_CATEGORY_APPLICATION, "main: no original game files found");
            Shutdown_Game_Log_();
            return EXIT_FAILURE;
#endif
        }
        const startup::e_save_import_result import_result = startup::Offer_Save_Import(
            user_paths::Get_Directory(user_paths::USER_DIRECTORY_CONFIG),
            user_paths::Get_Directory(user_paths::USER_DIRECTORY_DATA), original_game_directory,
            &startup::g_sdl_save_import_prompts);
        SDL_LogInfo(SDL_LOG_CATEGORY_APPLICATION, "save import result: %d", static_cast<int>(import_result));
    }
    if (standalone_app && !original_game_directory.empty()) {
        // However the folder was found, a LANGUAGE.INI beside the original files is read from there.
        user_paths::Add_Game_Asset_Directory(original_game_directory);
    }

#if defined(ORION2RE_DEBUG_BUILD)
    if (!turn_oracle::Prepare(&startup_options, &startup_error)) {
        SDL_LogError(SDL_LOG_CATEGORY_APPLICATION, "main: %s", startup_error.c_str());
        printf("%s\n", startup_error.c_str());
        Shutdown_Game_Log_();
        return EXIT_FAILURE;
    }
    if (turn_oracle::Is_Enabled() || save_load_smoke::Is_Enabled()) MOX2::skip_intro = 1;
#endif

    std::string game_directory;
    bool game_directory_ready;
#if defined(ORION2RE_DEBUG_BUILD)
    if (save_load_smoke::Is_Enabled()) {
        game_directory = save_load_smoke::Workspace();
        game_directory_ready = save_load_smoke::Enter_Workspace(&startup_error);
    } else
#endif
    if (standalone_app) {
        game_directory = user_paths::Get_Directory(user_paths::USER_DIRECTORY_DATA);
        game_directory_ready = startup::Set_Working_Directory(game_directory, &startup_error);
    } else {
        game_directory_ready = startup::Set_Game_Directory(&game_directory, &startup_error);
    }
    if (!game_directory_ready) {
        SDL_LogError(SDL_LOG_CATEGORY_APPLICATION, "main: %s", startup_error.c_str());
        Shutdown_Game_Log_();
        return -1;
    }

    std::string data_directory;
    bool data_directory_found = true;
    if (standalone_app) {
        // The bundle's data always wins; a base.zip under the user's folder must not take over.
        data_directory = standalone_resources;
    } else {
        data_directory_found = startup::Resolve_Data_Directory(game_directory,
            startup_options.save_load_smoke.empty() ? installed_datadir : nullptr, &data_directory);
    }
    if (!data_directory_found || vfs::Init(data_directory.c_str()) == 0) {
        SDL_LogError(SDL_LOG_CATEGORY_APPLICATION, "main: unable to initialize data directory '%s'", data_directory.c_str());
        Shutdown_Game_Log_();
        return -1;
    }
    SDL_LogInfo(SDL_LOG_CATEGORY_APPLICATION, "data directory: %s", data_directory.c_str());

    if (!original_game_directory.empty()) {
        if (vfs::Add_Raw_Search_Path(original_game_directory.c_str()) == 0) {
            SDL_LogError(SDL_LOG_CATEGORY_APPLICATION, "main: game-dir exceeds the supported path length");
            vfs::Shutdown();
            Shutdown_Game_Log_();
            return EXIT_FAILURE;
        }
        MOX2::use_explicit_game_directory = true;
        SDL_LogInfo(SDL_LOG_CATEGORY_APPLICATION, "original game directory: %s", original_game_directory.c_str());
    }

    if (user_paths::Is_Enabled()) {
        const std::string user_mods_path = std::string(user_paths::Get_Directory(user_paths::USER_DIRECTORY_DATA)) + "mods/";
        bool paths_valid = vfs::Set_User_Config_Path(user_paths::Get_Directory(user_paths::USER_DIRECTORY_CONFIG)) != 0 &&
            vfs::Set_User_Mods_Path(user_mods_path.c_str()) != 0 &&
            vfs::Add_Raw_Search_Path(game_directory.c_str()) != 0;
        for (const std::string& directory : user_paths::Get_Game_Asset_Directories()) {
            paths_valid = vfs::Add_Raw_Search_Path(directory.c_str()) != 0 && paths_valid;
        }
        if (!paths_valid) {
            SDL_LogError(SDL_LOG_CATEGORY_APPLICATION, "main: XDG search path exceeds the supported path length");
            vfs::Shutdown();
            Shutdown_Game_Log_();
            user_paths::Shutdown();
            return -1;
        }
    }

    orion2re::lua::Set_Lua_Output(Lua_Output_);
    config::s_effective_config effective_config;
    config::s_cfg_diagnostic config_diagnostic;
    bool config_loaded = false;
    const char* startup_config_path = startup_options.config_path.c_str();
    if (!config::Load_Startup_Config(startup_config_path, "base_game", &effective_config, &config_loaded, &config_diagnostic, startup_options.config_selected)) {
        char config_error[2048];
        snprintf(config_error, sizeof(config_error), "Failed to load configuration:\n%s:%u:%u: %s", config_diagnostic.location.source.empty() ? startup_config_path : config_diagnostic.location.source.c_str(), config_diagnostic.location.line, config_diagnostic.location.column, config_diagnostic.message.c_str());
        SDL_LogCritical(SDL_LOG_CATEGORY_APPLICATION, "%s", config_error);
        if (startup_options.save_load_smoke.empty()) {
            Show_Message_Box(nullptr, config_error, "Orion2 Redone", true);
        }
        orion2re::lua::Shutdown_Lua();
        config::Shutdown_Config_Loader();
        config::Shutdown_Runtime();
        vfs::Shutdown();
        Shutdown_Game_Log_();
        return -1;
    }
    SDL_LogInfo(SDL_LOG_CATEGORY_APPLICATION,
        config_loaded ? "configuration: loaded %s" : "configuration: %s not found; using defaults", startup_config_path);

    int result = platform::Run_Main_Loop(nullptr);
#if defined(ORION2RE_DEBUG_BUILD)
    if (save_load_smoke::Is_Enabled() && result == 0) result = save_load_smoke::Exit_Status();
    if (turn_oracle::Is_Enabled()) {
        if (result == 0) result = turn_oracle::Exit_Status();
        turn_oracle::Shutdown();
    }
#endif

    orion2re::lua::Shutdown_Lua();
    AIDATA::Reset(&AIDATA::state);
    config::Shutdown_Config_Loader();
    config::Shutdown_Runtime();
    vfs::Shutdown();
    Shutdown_Game_Log_();
    user_paths::Shutdown();

    return result;
}