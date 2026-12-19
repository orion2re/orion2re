#include "pch.h"

#include "doctest/doctest.h"
#include "game/user_paths.h"
#include "startup_directory.h"

#include <chrono>
#include <filesystem>
#include <fstream>

#if !defined(_WIN32)
#include <sys/stat.h>
#include <unistd.h>
#endif

namespace {
    namespace fs = std::filesystem;
    const char* const managed_variables[] = {
        "HOME",
        "XDG_CONFIG_HOME",
        "XDG_DATA_HOME",
        "XDG_STATE_HOME",
        "XDG_CACHE_HOME",
        "XDG_DATA_DIRS",
        "ORION2RE_XDG",
    };

    void Set_Variable_(const char* name, const std::string& value) {
        DOCTEST_REQUIRE(SDL_SetEnvironmentVariable(SDL_GetEnvironment(), name, value.c_str(), true));
    }

    void Unset_Variable_(const char* name) {
        SDL_UnsetEnvironmentVariable(SDL_GetEnvironment(), name);
    }

    struct s_user_environment {
        struct s_saved_variable {
            const char* name;
            bool present;
            std::string value;
        };
        fs::path root;
        std::vector<s_saved_variable> saved;

        s_user_environment() {
            root = fs::temp_directory_path() / ("orion2re-user-paths-" + std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()));
            fs::create_directories(root / "home");
            fs::create_directories(root / "install");
            for (const char* name : managed_variables) {
                const char* value = SDL_getenv(name);
                saved.push_back({name, value != nullptr, value != nullptr ? value : ""});
                Unset_Variable_(name);
            }
            Set_Variable_("HOME", Path("home"));
            Set_Variable_("XDG_DATA_DIRS", Path("system"));
            Set_Variable_("ORION2RE_XDG", "1");
        }

        ~s_user_environment() {
            user_paths::Shutdown();
            for (const s_saved_variable& variable : saved) {
                if (variable.present) {
                    SDL_SetEnvironmentVariable(SDL_GetEnvironment(), variable.name, variable.value.c_str(), true);
                } else {
                    Unset_Variable_(variable.name);
                }
            }
            std::error_code error;
            fs::permissions(root / "install", fs::perms::owner_all, fs::perm_options::add, error);
            fs::remove_all(root, error);
        }

        std::string Path(const char* relative) const {
            return (root / relative).string();
        }

        void Write_File(const char* relative, const char* contents) const {
            const fs::path full_path = root / relative;
            fs::create_directories(full_path.parent_path());
            std::ofstream output(full_path, std::ios::binary);
            DOCTEST_REQUIRE(output.good());
            output << contents;
            DOCTEST_REQUIRE(output.good());
        }

        bool Init() const {
            return user_paths::Init((Path("install") + "/").c_str(), true);
        }
    };

    std::string Redirect_(const char* path, bool writing = false) {
        char output[1024] = {};
        return user_paths::Redirect_Legacy_Path(path, writing, output, sizeof(output)) ? output : "";
    }

#if !defined(_WIN32)
    // File names are matched without regard to case, so the spelling of the answer
    // depends on the file system.
    bool Same_Path_(const std::string& actual, const std::string& expected) {
        return strcasecmp(actual.c_str(), expected.c_str()) == 0;
    }
#endif
} // namespace

DOCTEST_TEST_SUITE("user paths") {
    DOCTEST_TEST_CASE("session directory isolates user files with or without XDG initialization") {
        s_user_environment environment;
        environment.Write_File("install/ORIONCD.INI", ".");
        for (bool xdg : {false, true}) {
            const bool enabled = user_paths::Init((environment.Path("install") + "/").c_str(), xdg);
#if defined(_WIN32)
            // The fixture's native Windows HOME is not a POSIX absolute path.
            DOCTEST_REQUIRE_FALSE(enabled);
#else
            DOCTEST_REQUIRE(enabled == xdg);
#endif
            DOCTEST_CHECK(user_paths::Is_Enabled() == enabled);
            const auto asset_paths = user_paths::Get_Game_Asset_Directories();
            const std::string directory = environment.Path("session");
            user_paths::Set_Session_Directory(directory);
            DOCTEST_CHECK(user_paths::Save_Backup_Directory() == directory + "/saves/");
            for (const char* name : {"SAVE10.GAM", GAME_SETTINGS_FILENAME, "HOF.M2", "LANGUAGE.INI", "TEMP.TMP"}) {
                DOCTEST_CHECK(Redirect_(name, true) == directory + "/" + name);
                DOCTEST_CHECK(Redirect_(name, false) == directory + "/" + name);
            }
            DOCTEST_CHECK(user_paths::Is_Enabled() == enabled);
            DOCTEST_CHECK(Redirect_("ORIONCD.INI") == (enabled ? environment.Path("install/ORIONCD.INI") : ""));
            DOCTEST_CHECK(Redirect_("ORIONCD.INI", true).empty());
            DOCTEST_CHECK(Redirect_("explicit/SAVE1.GAM", true).empty());
            DOCTEST_CHECK(user_paths::Get_Game_Asset_Directories() == asset_paths);
            user_paths::Set_Session_Directory("");
            DOCTEST_CHECK(Redirect_("SAVE10.GAM", true) != directory + "/SAVE10.GAM");
            user_paths::Shutdown();
            DOCTEST_CHECK(Redirect_("SAVE10.GAM", true).empty());
        }
    }

    DOCTEST_TEST_CASE("non-XDG platforms and writable portable installations stay isolated") {
        s_user_environment environment;
        DOCTEST_CHECK_FALSE(user_paths::Init((environment.Path("install") + "/").c_str(), false));
        DOCTEST_CHECK_FALSE(user_paths::Is_Enabled());
        DOCTEST_CHECK(user_paths::Save_Backup_Directory() == "data/saves/");
        DOCTEST_CHECK(Redirect_("SAVE1.GAM", true).empty());

        Unset_Variable_("ORION2RE_XDG");
        DOCTEST_CHECK_FALSE(environment.Init());
        DOCTEST_CHECK_FALSE(fs::exists(environment.Path("home/.local/share/orion2re")));
        DOCTEST_CHECK(user_paths::Get_Game_Asset_Directories().empty());
    }

#if !defined(_WIN32)
    DOCTEST_TEST_CASE("Find_Home_Directory drops the trailing separator") {
        s_user_environment environment;
        std::string home;
        DOCTEST_REQUIRE(user_paths::Find_Home_Directory(&home));
        DOCTEST_CHECK(home == environment.Path("home"));
        Set_Variable_("HOME", environment.Path("home") + "/");
        DOCTEST_REQUIRE(user_paths::Find_Home_Directory(&home));
        DOCTEST_CHECK(home == environment.Path("home"));
    }

    DOCTEST_TEST_CASE("XDG mode uses home defaults and private directories") {
        s_user_environment environment;
        DOCTEST_REQUIRE(environment.Init());
        DOCTEST_CHECK(user_paths::Save_Backup_Directory() == environment.Path("home/.local/share/orion2re/saves/"));
        const char* defaults[] = {"home/.config/orion2re/", "home/.local/share/orion2re/", "home/.local/state/orion2re/", "home/.cache/orion2re/"};
        for (int index = 0; index < user_paths::USER_DIRECTORY_COUNT; ++index) {
            const char* path = user_paths::Get_Directory(static_cast<user_paths::e_user_directory>(index));
            DOCTEST_CHECK(std::string(path) == environment.Path(defaults[index]));
            DOCTEST_CHECK(fs::is_directory(path));
#if !defined(_WIN32)
            struct stat info;
            DOCTEST_REQUIRE(stat(path, &info) == 0);
            DOCTEST_CHECK((info.st_mode & 0777) == 0700);
#endif
        }
    }

    DOCTEST_TEST_CASE("XDG paths accept absolute overrides and reject relative or empty values") {
        s_user_environment environment;
        Set_Variable_("XDG_CONFIG_HOME", environment.Path("config"));
        Set_Variable_("XDG_DATA_HOME", environment.Path("data") + "/");
        Set_Variable_("XDG_STATE_HOME", "relative/state");
        Set_Variable_("XDG_CACHE_HOME", "");
        Set_Variable_("XDG_DATA_DIRS", environment.Path("first") + ":relative::" + environment.Path("second") + "/");
        DOCTEST_REQUIRE(environment.Init());
        DOCTEST_CHECK(std::string(user_paths::Get_Directory(user_paths::USER_DIRECTORY_CONFIG)) == environment.Path("config/orion2re/"));
        DOCTEST_CHECK(std::string(user_paths::Get_Directory(user_paths::USER_DIRECTORY_DATA)) == environment.Path("data/orion2re/"));
        DOCTEST_CHECK(std::string(user_paths::Get_Directory(user_paths::USER_DIRECTORY_STATE)) == environment.Path("home/.local/state/orion2re/"));
        DOCTEST_CHECK(std::string(user_paths::Get_Directory(user_paths::USER_DIRECTORY_CACHE)) == environment.Path("home/.cache/orion2re/"));
        const auto& paths = user_paths::Get_Game_Asset_Directories();
        DOCTEST_REQUIRE(paths.size() == 4);
        DOCTEST_CHECK(paths[0] == environment.Path("data/orion2re/game/"));
        DOCTEST_CHECK(paths[1] == environment.Path("data/orion2re/"));
        DOCTEST_CHECK(paths[2] == environment.Path("first/orion2re/game/"));
        DOCTEST_CHECK(paths[3] == environment.Path("second/orion2re/game/"));
    }

#if !defined(_WIN32)
    DOCTEST_TEST_CASE("macOS app directories ignore XDG and portable-mode inputs") {
        s_user_environment environment;
        Set_Variable_("XDG_CONFIG_HOME", environment.Path("xdg/config"));
        Set_Variable_("XDG_DATA_HOME", environment.Path("xdg/data"));
        Set_Variable_("XDG_STATE_HOME", environment.Path("xdg/state"));
        Set_Variable_("XDG_CACHE_HOME", environment.Path("xdg/cache"));
        Set_Variable_("ORION2RE_XDG", "0");
        environment.Write_File("install/ORIONCD.INI", ".");
        environment.Write_File("install/LANGUAGE.INI", "english");
        DOCTEST_REQUIRE(user_paths::Init_Mac_Application((environment.Path("install") + "/").c_str()));
        DOCTEST_CHECK(user_paths::Is_Enabled());
        const char* expected[] = {
            "home/Library/Application Support/orion2re/",
            "home/Library/Application Support/orion2re/",
            "home/Library/Logs/orion2re/",
            "home/Library/Caches/orion2re/",
        };
        for (int index = 0; index < user_paths::USER_DIRECTORY_COUNT; ++index) {
            const char* path = user_paths::Get_Directory(static_cast<user_paths::e_user_directory>(index));
            DOCTEST_CHECK(std::string(path) == environment.Path(expected[index]));
            struct stat info;
            DOCTEST_REQUIRE(stat(path, &info) == 0);
            DOCTEST_CHECK(S_ISDIR(info.st_mode));
            DOCTEST_CHECK((info.st_mode & 0777) == 0700);
        }
        DOCTEST_CHECK_FALSE(fs::exists(environment.Path("xdg")));
        DOCTEST_CHECK_FALSE(fs::exists(environment.Path("home/.local")));
        DOCTEST_CHECK(user_paths::Get_Game_Asset_Directories().empty());
        DOCTEST_CHECK(user_paths::Save_Backup_Directory() == environment.Path("home/Library/Application Support/orion2re/saves/"));
    }

    DOCTEST_TEST_CASE("macOS app redirects legacy files into the user directories") {
        s_user_environment environment;
        environment.Write_File("install/ORIONCD.INI", ".");
        environment.Write_File("install/LANGUAGE.INI", "english");
        DOCTEST_REQUIRE(user_paths::Init_Mac_Application((environment.Path("install") + "/").c_str()));
        const std::string support = environment.Path("home/Library/Application Support/orion2re/");
        for (const char* name : {"SAVE3.GAM", GAME_SETTINGS_FILENAME, "HOF.M2", "ORION2RE.RAC"}) {
            DOCTEST_CHECK(Redirect_(name, true) == support + name);
            DOCTEST_CHECK(Redirect_(name, false) == support + name);
        }
        DOCTEST_CHECK(Redirect_("TEMP.TMP", true) == environment.Path("home/Library/Caches/orion2re/TEMP.TMP"));
        // Read-only installation files still come from the app's resources.
        DOCTEST_CHECK(Redirect_("ORIONCD.INI") == environment.Path("install/ORIONCD.INI"));
        DOCTEST_CHECK(Redirect_("LANGUAGE.INI") == environment.Path("install/LANGUAGE.INI"));
        DOCTEST_CHECK(Redirect_("LANGUAGE.INI", true) == support + "LANGUAGE.INI");
        DOCTEST_CHECK(Redirect_("explicit/SAVE1.GAM", true).empty());
        user_paths::Shutdown();
        DOCTEST_CHECK_FALSE(user_paths::Is_Enabled());
        DOCTEST_CHECK(Redirect_("SAVE3.GAM", true).empty());
    }

    DOCTEST_TEST_CASE("macOS app finds language.ini and ORIONCD.INI beside the original game files") {
        s_user_environment environment;
        // Not meaningful while user paths are disabled.
        DOCTEST_CHECK_FALSE(user_paths::Add_Game_Asset_Directory(environment.Path("game")));
        DOCTEST_CHECK(user_paths::Get_Game_Asset_Directories().empty());

        environment.Write_File("game/Language.ini", "german");
        environment.Write_File("game/orioncd.ini", "cd");
        DOCTEST_REQUIRE(user_paths::Init_Mac_Application((environment.Path("install") + "/").c_str()));
        // No installation copy yet: the answer is the user folder, where the player's copy would go.
        DOCTEST_CHECK(Same_Path_(Redirect_("LANGUAGE.INI"), environment.Path("home/Library/Application Support/orion2re/LANGUAGE.INI")));
        DOCTEST_CHECK(Redirect_("ORIONCD.INI").empty());

        DOCTEST_CHECK_FALSE(user_paths::Add_Game_Asset_Directory(""));
        DOCTEST_REQUIRE(user_paths::Add_Game_Asset_Directory(environment.Path("game")));
        DOCTEST_REQUIRE(user_paths::Add_Game_Asset_Directory(environment.Path("game") + "/"));
        const auto& paths = user_paths::Get_Game_Asset_Directories();
        DOCTEST_REQUIRE(paths.size() == 1);
        DOCTEST_CHECK(paths[0] == environment.Path("game") + "/");

        Clear_Directory_Indexes();
        // Case variants of the file name are found; the folder itself is never written.
        DOCTEST_CHECK(Same_Path_(Redirect_("LANGUAGE.INI"), environment.Path("game/Language.ini")));
        DOCTEST_CHECK(Same_Path_(Redirect_("language.ini"), environment.Path("game/Language.ini")));
        DOCTEST_CHECK(Same_Path_(Redirect_("ORIONCD.INI"), environment.Path("game/orioncd.ini")));
        DOCTEST_CHECK(Same_Path_(Redirect_("LANGUAGE.INI", true), environment.Path("home/Library/Application Support/orion2re/LANGUAGE.INI")));
        DOCTEST_CHECK(Redirect_("ORIONCD.INI", true).empty());
        DOCTEST_CHECK(Same_Path_(Redirect_("HOF.M2"), environment.Path("home/Library/Application Support/orion2re/HOF.M2")));

        // The player's own copy wins, whatever its case.
        environment.Write_File("home/Library/Application Support/orion2re/language.INI", "english");
        Clear_Directory_Indexes();
        DOCTEST_CHECK(Same_Path_(Redirect_("LANGUAGE.INI"), environment.Path("home/Library/Application Support/orion2re/language.INI")));

        // The app's own copy is searched before the game folder.
        environment.Write_File("install/LANGUAGE.INI", "french");
        Clear_Directory_Indexes();
        fs::remove(environment.root / "home/Library/Application Support/orion2re/language.INI");
        DOCTEST_CHECK(Same_Path_(Redirect_("LANGUAGE.INI"), environment.Path("install/LANGUAGE.INI")));

        DOCTEST_CHECK(fs::exists(environment.root / "game/Language.ini"));
        DOCTEST_CHECK(fs::exists(environment.root / "game/orioncd.ini"));
        size_t entries = 0;
        for (const auto& entry : fs::directory_iterator(environment.root / "game")) {
            (void)entry;
            ++entries;
        }
        DOCTEST_CHECK(entries == 2);
    }

    DOCTEST_TEST_CASE("macOS app initialization failure stays disabled") {
        s_user_environment environment;
        // A reinitialization must not keep the previous enabled state.
        DOCTEST_REQUIRE(user_paths::Init_Mac_Application((environment.Path("install") + "/").c_str()));
        environment.Write_File("blocked", "not a directory");
        Set_Variable_("HOME", environment.Path("blocked"));
        DOCTEST_CHECK_FALSE(user_paths::Init_Mac_Application((environment.Path("install") + "/").c_str()));
        DOCTEST_CHECK_FALSE(user_paths::Is_Enabled());
        DOCTEST_CHECK(std::string(user_paths::Get_Directory(user_paths::USER_DIRECTORY_DATA)).empty());
        DOCTEST_CHECK(user_paths::Save_Backup_Directory() == "data/saves/");
        DOCTEST_CHECK(Redirect_("SAVE1.GAM", true).empty());
        DOCTEST_CHECK_FALSE(user_paths::Init_Mac_Application(nullptr));
        DOCTEST_CHECK_FALSE(user_paths::Is_Enabled());
    }
#else
    DOCTEST_TEST_CASE("macOS app directories are unavailable on Windows") {
        s_user_environment environment;
        DOCTEST_CHECK_FALSE(user_paths::Init_Mac_Application((environment.Path("install") + "/").c_str()));
        DOCTEST_CHECK_FALSE(user_paths::Is_Enabled());
    }
#endif

    DOCTEST_TEST_CASE("environment override takes precedence over marker and clears all XDG state") {
        s_user_environment environment;
        DOCTEST_REQUIRE(environment.Init());
        Set_Variable_("ORION2RE_XDG", "");
        DOCTEST_CHECK_FALSE(environment.Init());
        environment.Write_File("install/xdg", "");
        DOCTEST_CHECK(environment.Init());
        Set_Variable_("ORION2RE_XDG", "0");
        DOCTEST_CHECK_FALSE(environment.Init());
        DOCTEST_CHECK_FALSE(user_paths::Is_Enabled());
        DOCTEST_CHECK(user_paths::Get_Game_Asset_Directories().empty());
        DOCTEST_CHECK(std::string(user_paths::Get_Directory(user_paths::USER_DIRECTORY_DATA)).empty());
        DOCTEST_CHECK(Redirect_("SAVE1.GAM", true).empty());
        DOCTEST_CHECK(Redirect_("ORIONCD.INI").empty());
    }

#if !defined(_WIN32)
    DOCTEST_TEST_CASE("read-only executable directory selects XDG unless portable mode is forced") {
        s_user_environment environment;
        Unset_Variable_("ORION2RE_XDG");
        fs::permissions(environment.root / "install", fs::perms::owner_read | fs::perms::owner_exec);
        if (access(environment.Path("install").c_str(), W_OK) == 0) return;
        DOCTEST_CHECK(environment.Init());
        Set_Variable_("ORION2RE_XDG", "0");
        DOCTEST_CHECK_FALSE(environment.Init());
    }
#endif

    DOCTEST_TEST_CASE("legacy names map to the right directories and explicit paths are untouched") {
        s_user_environment environment;
        DOCTEST_REQUIRE(environment.Init());
        DOCTEST_CHECK(Redirect_("SAVE10.GAM", true) == environment.Path("home/.local/share/orion2re/SAVE10.GAM"));
        DOCTEST_CHECK(Redirect_("save?.gam") == environment.Path("home/.local/share/orion2re/save?.gam"));
        DOCTEST_CHECK(Redirect_("HOF.M2") == environment.Path("home/.local/share/orion2re/HOF.M2"));
        DOCTEST_CHECK(Redirect_("ORION2RE.RAC", true) == environment.Path("home/.local/share/orion2re/ORION2RE.RAC"));
        DOCTEST_CHECK(Redirect_("ORION2RE.SET", true) == environment.Path("home/.config/orion2re/ORION2RE.SET"));
        DOCTEST_CHECK(Redirect_("TEMP.TMP", true) == environment.Path("home/.cache/orion2re/TEMP.TMP"));
        DOCTEST_CHECK(Redirect_("ORION2.LBX").empty());
        DOCTEST_CHECK(Redirect_("saves/SAVE1.GAM", true).empty());
        DOCTEST_CHECK(Redirect_("C:SAVE1.GAM", true).empty());
        DOCTEST_CHECK(Redirect_("./language.ini", true).empty());

        char small[4] = {};
        DOCTEST_CHECK(user_paths::Redirect_Legacy_Path("SAVE1.GAM", true, small, sizeof(small)));
        DOCTEST_CHECK(small[0] == '\0');
        DOCTEST_CHECK(errno == ENAMETOOLONG);
    }

    DOCTEST_TEST_CASE("installation INI files use executable installed and XDG fallback directories") {
        s_user_environment environment;
        environment.Write_File("home/.local/share/orion2re/game/ORIONCD.INI", "game");
        environment.Write_File("home/.local/share/orion2re/ORIONCD.INI", "root");
        environment.Write_File("system/orion2re/game/LANGUAGE.INI", "1");
        DOCTEST_REQUIRE(environment.Init());
        DOCTEST_CHECK(strcasecmp(Redirect_("orioncd.ini").c_str(), environment.Path("home/.local/share/orion2re/game/ORIONCD.INI").c_str()) == 0);
        DOCTEST_CHECK(strcasecmp(Redirect_("language.ini").c_str(), environment.Path("system/orion2re/game/LANGUAGE.INI").c_str()) == 0);
        DOCTEST_CHECK(Redirect_("language.ini", true) == environment.Path("home/.config/orion2re/language.ini"));
        environment.Write_File("home/.config/orion2re/language.ini", "2");
        DOCTEST_CHECK(Redirect_("language.ini") == environment.Path("home/.config/orion2re/language.ini"));

        environment.Write_File("installed/ORIONCD.INI", "installed");
        DOCTEST_REQUIRE(user_paths::Init((environment.Path("install") + "/").c_str(), true, environment.Path("installed").c_str()));
        DOCTEST_CHECK(strcasecmp(Redirect_("orioncd.ini").c_str(), environment.Path("installed/ORIONCD.INI").c_str()) == 0);
        environment.Write_File("install/orioncd.ini", "executable");
        DOCTEST_CHECK(strcasecmp(Redirect_("ORIONCD.INI").c_str(), environment.Path("install/orioncd.ini").c_str()) == 0);
        DOCTEST_CHECK(Redirect_("ORIONCD.INI", true).empty());
    }

    DOCTEST_TEST_CASE("legacy helpers write list reopen timestamp and delete XDG saves") {
        s_user_environment environment;
        DOCTEST_REQUIRE(environment.Init());
        FILE* file = fopen_case("SAVE3.GAM", "wb");
        DOCTEST_REQUIRE(file != nullptr);
        fputs("save", file);
        fclose(file);
        DOCTEST_CHECK(File_Exists("save3.gam"));
        DOCTEST_CHECK(fs::is_regular_file(environment.Path("home/.local/share/orion2re/SAVE3.GAM")));
        file = fopen_case("save3.gam", "rb");
        DOCTEST_REQUIRE(file != nullptr);
        char contents[5] = {};
        DOCTEST_CHECK(fread(contents, 1, 4, file) == 4);
        DOCTEST_CHECK(std::string(contents) == "save");
        fclose(file);
        char found[64] = {};
        DOCTEST_REQUIRE(dos::DIR("save?.gam", found, sizeof(found)));
        DOCTEST_CHECK(std::string(found) == "SAVE3.GAM");
        DOCTEST_CHECK(dos::Time_Stamp(found) != nullptr);
        dos::Delete_File(found);
        DOCTEST_CHECK_FALSE(File_Exists("SAVE3.GAM"));
        DOCTEST_CHECK_FALSE(dos::DIR("save?.gam", found, sizeof(found)));
    }

    DOCTEST_TEST_CASE("runtime data never selects an XDG runtime tree regardless of mode") {
        s_user_environment environment;
        environment.Write_File("home/.local/share/orion2re/data/base.zip", "user runtime marker");
        environment.Write_File("installed/data/base.zip", "installed runtime marker");
        const std::string installed = environment.Path("installed");
        for (const char* mode : {"0", "1"}) {
            Set_Variable_("ORION2RE_XDG", mode);
            environment.Init();
            std::string directory;
            DOCTEST_REQUIRE(startup::Resolve_Data_Directory(environment.Path("install"), installed.c_str(), &directory));
            DOCTEST_CHECK(directory == installed);
            DOCTEST_REQUIRE(startup::Resolve_Data_Directory(environment.Path("install"), nullptr, &directory));
            DOCTEST_CHECK(directory == environment.Path("install"));
        }
    }

    DOCTEST_TEST_CASE("case-insensitive lookups follow changes to an indexed directory") {
        s_user_environment environment;
        environment.Write_File("assets/FIRST.LBX", "first");
        // Old enough for the listing to be kept between lookups. A
        // case-insensitive filesystem resolves the names without the index,
        // so the results are compared by file, not by spelling.
        fs::last_write_time(environment.root / "assets", fs::file_time_type::clock::now() - std::chrono::hours(1));
        char resolved[1024] = {};
        DOCTEST_REQUIRE(Resolve_File_Path_Case(environment.Path("assets/first.lbx").c_str(), resolved, sizeof(resolved)));
        DOCTEST_CHECK(fs::equivalent(resolved, environment.Path("assets/FIRST.LBX")));
        DOCTEST_CHECK_FALSE(Resolve_File_Path_Case(environment.Path("assets/second.lbx").c_str(), resolved, sizeof(resolved)));
        environment.Write_File("assets/SECOND.LBX", "second");
        DOCTEST_REQUIRE(Resolve_File_Path_Case(environment.Path("assets/second.lbx").c_str(), resolved, sizeof(resolved)));
        DOCTEST_CHECK(fs::equivalent(resolved, environment.Path("assets/SECOND.LBX")));
        fs::remove(environment.root / "assets" / "FIRST.LBX");
        DOCTEST_CHECK_FALSE(Resolve_File_Path_Case(environment.Path("assets/first.lbx").c_str(), resolved, sizeof(resolved)));
    }

    DOCTEST_TEST_CASE("clearing the directory indexes finds a file added with the directory time preserved") {
        s_user_environment environment;
        environment.Write_File("assets/FIRST.LBX", "first");
        const fs::path assets = environment.root / "assets";
        fs::last_write_time(assets, fs::file_time_type::clock::now() - std::chrono::hours(1));
        const fs::file_time_type indexed_time = fs::last_write_time(assets);
        // Only a case-sensitive filesystem reaches the index for a file that exists.
        const bool case_sensitive = !fs::exists(assets / "first.lbx");
        char resolved[1024] = {};
        DOCTEST_CHECK_FALSE(Resolve_File_Path_Case(environment.Path("assets/second.lbx").c_str(), resolved, sizeof(resolved)));
        environment.Write_File("assets/SECOND.LBX", "second");
        fs::last_write_time(assets, indexed_time);
        if (case_sensitive) {
            // The kept listing answers, which is what makes repeat lookups cheap.
            DOCTEST_CHECK_FALSE(Resolve_File_Path_Case(environment.Path("assets/second.lbx").c_str(), resolved, sizeof(resolved)));
        }
        Clear_Directory_Indexes();
        DOCTEST_REQUIRE(Resolve_File_Path_Case(environment.Path("assets/second.lbx").c_str(), resolved, sizeof(resolved)));
        DOCTEST_CHECK(fs::equivalent(resolved, environment.Path("assets/SECOND.LBX")));
    }
#endif
}
