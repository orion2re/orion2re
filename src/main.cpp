#include "pch.h"

#include <SDL3/SDL_main.h>
#if defined(ORION2RE_ASAN_BUILD)
#include <sanitizer/common_interface_defs.h>
#endif

#include "config/config_loader.h"
#include "config/text_encoding.h"
#include "game/save_load_smoke.h"
#include "game/user_paths.h"
#include "game/turn_oracle.h"
#include "lua/lua_mod_runtime.h"
#include "startup_directory.h"
#include "startup_options.h"
#include "startup/application_paths.h"
#include "startup/game_location.h"
#include "game/file_io.h"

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
    if (!file_io::Plain_Output(file_io::Path(logs_path), true) || !SDL_CreateDirectory(logs_path.c_str())) {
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
    if (!file_io::Plain_Output(file_io::Path(log_file_path), false)) return;
    _game_log_file = file_io::Open(log_file_path.c_str(), "w");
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
    if (!file_io::Plain_Output(file_io::Path(logs_path), true) || !SDL_CreateDirectory(logs_path)) {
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
        FILE* stderr_log = file_io::Plain_Output(file_io::Path(stderr_path), false) ? file_io::Open(stderr_path, "a") : nullptr;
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
    startup::s_application_paths application_paths;
    bool use_bundle_icon = false;
    const bool isolated_smoke = !startup_options.save_load_smoke.empty() && startup_options.data_directory.empty();
    if (!startup_options_valid) {
        fprintf(stderr, "%s\n", startup_error.c_str());
        if (!startup_options.no_dialog && !startup_options.print_paths) Show_Message_Box(nullptr, startup_error.c_str(), "Orion2 Redone", true);
        return EXIT_FAILURE;
    }
    if (!isolated_smoke) {
        startup::s_platform_context context;
        const auto* services = startup::Native_Platform_Services();
        bool cancelled = false;
        if (!services->get_context(&context, &startup_error) ||
            !startup::Resolve_Application_Paths(&startup_options, &context, installed_datadir,
                services, &application_paths, &cancelled, &startup_error, vfs::Check_Resources)) {
            if (cancelled) return EXIT_SUCCESS;
            fprintf(stderr, "%s\n", startup_error.c_str());
            if (!startup_options.no_dialog && !startup_options.print_paths) Show_Message_Box(nullptr, startup_error.c_str(), "Orion2 Redone", true);
            return EXIT_FAILURE;
        }
        use_bundle_icon = !context.bundle_directory.empty();
        if (startup_options.print_paths) {
            printf("resources: %s\ngame: %s\nwritable: %s\nmode: %s\nsource: %s\nvalidation: %s\n",
                file_io::Text(application_paths.resources_directory).c_str(), file_io::Text(application_paths.game_directory).c_str(),
                file_io::Text(application_paths.writable_directory).c_str(), application_paths.portable ? "portable" : "user",
                application_paths.game_source.c_str(), application_paths.diagnostic.c_str());
            return EXIT_SUCCESS;
        }
        if (!startup::Prepare_Writable_Directory(&application_paths, &startup_error)) {
            fprintf(stderr, "%s\n", startup_error.c_str());
            if (!startup_options.no_dialog) Show_Message_Box(nullptr, startup_error.c_str(), "Orion2 Redone", true);
            return EXIT_FAILURE;
        }
        user_paths::Init_Compact(file_io::Text(application_paths.writable_directory),
            file_io::Text(application_paths.game_directory), application_paths.portable);
        fprintf(stderr, "Original assets: %s: %s\n", file_io::Text(application_paths.game_directory).c_str(), application_paths.diagnostic.c_str());
    }
    MOX2::skip_intro = startup_options.skip_intro ? 1 : 0;
    MOX::cmd_line_seed = startup_options.seed;
    MAINMENU::autoload_save_slot = static_cast<int16_t>(startup_options.load_save - 1);

    std::string original_game_directory;
    if (!isolated_smoke) original_game_directory = file_io::Text(application_paths.game_directory);
    if (isolated_smoke && !startup::Resolve_Game_Asset_Directory(startup_options.game_directory, &original_game_directory, &startup_error)) {
        SDL_LogError(SDL_LOG_CATEGORY_APPLICATION, "main: %s", startup_error.c_str());
        printf("%s\n", startup_error.c_str());
        return EXIT_FAILURE;
    }

#if defined(ORION2RE_DEBUG_BUILD)
    if (!turn_oracle::Prepare(&startup_options, &startup_error)) {
        SDL_LogError(SDL_LOG_CATEGORY_APPLICATION, "main: %s", startup_error.c_str());
        printf("%s\n", startup_error.c_str());
        return EXIT_FAILURE;
    }
    if (turn_oracle::Is_Enabled() || save_load_smoke::Is_Enabled()) MOX2::skip_intro = 1;
#endif

    std::string game_directory;
    bool game_directory_ready;
#if defined(ORION2RE_DEBUG_BUILD)
    if (isolated_smoke) {
        game_directory = save_load_smoke::Workspace();
        game_directory_ready = save_load_smoke::Enter_Workspace(&startup_error);
    } else
#endif
    {
        game_directory = file_io::Text(application_paths.writable_directory);
        std::error_code code;
        std::filesystem::current_path(application_paths.writable_directory, code);
        game_directory_ready = !code;
        if (code) startup_error = "Cannot enter writable directory: " + code.message();
        Clear_Directory_Indexes();
    }
    if (!game_directory_ready) {
        SDL_LogError(SDL_LOG_CATEGORY_APPLICATION, "main: %s", startup_error.c_str());
        return -1;
    }

    std::string data_directory;
    bool vfs_ready;
    if (isolated_smoke) {
        vfs_ready = startup::Resolve_Data_Directory(game_directory, nullptr, &data_directory) && vfs::Init(data_directory.c_str()) != 0;
    } else {
        data_directory = file_io::Text(application_paths.resources_directory);
        vfs_ready = vfs::Init_Directories(data_directory.c_str(), original_game_directory.c_str(), game_directory.c_str()) != 0;
    }
    if (!vfs_ready) {
        SDL_LogError(SDL_LOG_CATEGORY_APPLICATION, "main: unable to initialize data directory '%s'", data_directory.c_str());
        startup_error = "Unable to load Orion2 Redone resources from '" + data_directory + "'. The archive may be damaged or a path may be too long.";
        fprintf(stderr, "%s\n", startup_error.c_str());
        if (!isolated_smoke && !startup_options.no_dialog) Show_Message_Box(nullptr, startup_error.c_str(), "Orion2 Redone", true);
        return -1;
    }
    if (!isolated_smoke && !application_paths.legacy_cd_directory.empty() &&
        !vfs::Set_Raw_Fallback_Path(file_io::Text(application_paths.legacy_cd_directory).c_str())) {
        SDL_LogError(SDL_LOG_CATEGORY_APPLICATION, "main: legacy CD path is too long");
        vfs::Shutdown();
        return EXIT_FAILURE;
    }

    if (!original_game_directory.empty()) {
        if (vfs::Add_Raw_Search_Path(original_game_directory.c_str()) == 0) {
            SDL_LogError(SDL_LOG_CATEGORY_APPLICATION, "main: game-dir exceeds the supported path length");
            vfs::Shutdown();
            return EXIT_FAILURE;
        }
        MOX2::use_explicit_game_directory = true;
    }

    orion2re::lua::Set_Lua_Output(Lua_Output_);
    config::s_effective_config effective_config;
    config::s_cfg_diagnostic config_diagnostic;
    bool config_loaded = false;
    const char* startup_config_path = startup_options.config_path.c_str();
    bool config_ok = config::Load_Startup_Config(startup_config_path, "base_game", &effective_config, &config_loaded, &config_diagnostic, startup_options.config_selected);
    if (config_ok && application_paths.portable) {
        constexpr char setting[] = "interface.portable_output_subdir";
        config::t_variable_id id;
        config_ok = config::Find_Variable(setting, sizeof(setting) - 1, &id);
        if (config_ok) {
            const auto& value = effective_config.state.values.Read(id).string_value;
            std::string subdir;
            config::Decode_Cp850_To_Utf8(value.data(), value.size(), &subdir);
            std::filesystem::path output_dir;
            config_ok = startup::Prepare_Portable_Output_Directory(application_paths, subdir, &output_dir, &startup_error);
            if (config_ok) {
                user_paths::Set_Portable_Output_Directory(file_io::Text(output_dir));
            } else {
                config_diagnostic.location = effective_config.provenance.Read(id).location;
            }
        } else {
            startup_error = "Unable to read the portable output setting.";
        }
        if (!config_ok) config_diagnostic.message = std::string(setting) + ": " + startup_error;
    }
    if (!config_ok) {
        char config_error[2048];
        snprintf(config_error, sizeof(config_error), "Failed to load configuration:\n%s:%u:%u: %s", config_diagnostic.location.source.empty() ? startup_config_path : config_diagnostic.location.source.c_str(), config_diagnostic.location.line, config_diagnostic.location.column, config_diagnostic.message.c_str());
        fprintf(stderr, "%s\n", config_error);
        if (startup_options.save_load_smoke.empty() && !startup_options.no_dialog) {
            Show_Message_Box(nullptr, config_error, "Orion2 Redone", true);
        }
        orion2re::lua::Shutdown_Lua();
        config::Shutdown_Config_Loader();
        config::Shutdown_Runtime();
        vfs::Shutdown();
        return EXIT_FAILURE;
    }

#if defined(_WIN32) && !defined(ORION2RE_ASAN_BUILD)
    const std::wstring crash_parent = file_io::Path(isolated_smoke ? startup_options.save_load_smoke.c_str() :
        user_paths::Get_Directory(user_paths::USER_DIRECTORY_STATE)).wstring();
    const bool crash_handler_installed = crash_dump::Install_Windows_Handler(crash_parent.c_str());
#endif
    if (logging_enabled) Configure_Game_Log_();
#if defined(_WIN32) && !defined(ORION2RE_ASAN_BUILD)
    if (!crash_handler_installed) {
        SDL_LogWarn(SDL_LOG_CATEGORY_APPLICATION, "unable to initialize Windows crash dumps");
    }
#endif
#if defined(ORION2RE_ASAN_BUILD)
    Configure_Sanitizer_Runtime_();
#endif

    SDL_LogInfo(SDL_LOG_CATEGORY_APPLICATION, "data directory: %s", data_directory.c_str());
    if (!original_game_directory.empty()) {
        SDL_LogInfo(SDL_LOG_CATEGORY_APPLICATION, "original game directory: %s", original_game_directory.c_str());
    }
    SDL_LogInfo(SDL_LOG_CATEGORY_APPLICATION,
        config_loaded ? "configuration: loaded %s" : "configuration: %s not found; using defaults", startup_config_path);
    if (application_paths.remember_game && !startup::Save_Game_Location(application_paths.writable_directory,
            application_paths.game_directory, &startup_error)) fprintf(stderr, "%s\n", startup_error.c_str());

    int result = platform::Run_Main_Loop(use_bundle_icon);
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