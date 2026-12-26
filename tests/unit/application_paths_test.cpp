#include "pch.h"

#include "doctest/doctest.h"
#include "startup/application_paths.h"
#include "startup/game_discovery.h"
#include "startup/game_location.h"
#include "game/file_io.h"
#include "game/sha256.h"

#include <chrono>
#include <fstream>

namespace {
    namespace fs = std::filesystem;

    struct s_fixture {
        fs::path root = fs::temp_directory_path() / ("orion2re-paths-" + std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()));
        startup::s_platform_context context;
        struct s_environment_value {
            const char* name;
            bool present;
            std::string value;
        };
        std::vector<s_environment_value> environment;

        s_fixture() {
            for (const char* name : {"ORION2RE_PATH_MODE", "ORION2RE_XDG"}) {
                const char* value = SDL_getenv(name);
                environment.push_back({name, value != nullptr, value != nullptr ? value : ""});
                SDL_UnsetEnvironmentVariable(SDL_GetEnvironment(), name);
            }
            context.executable_directory = root / "bin";
            context.user_directory = root / "user";
            context.home = root / "home";
            Write(context.executable_directory / "data/base.zip", "marker");
        }
        ~s_fixture() {
            for (const auto& entry : environment) {
                if (entry.present) {
                    SDL_SetEnvironmentVariable(SDL_GetEnvironment(), entry.name, entry.value.c_str(), true);
                } else {
                    SDL_UnsetEnvironmentVariable(SDL_GetEnvironment(), entry.name);
                }
            }
            std::error_code error;
            fs::remove_all(root, error);
        }
        void Write(const fs::path& path, const std::string& data) {
            fs::create_directories(path.parent_path());
            std::ofstream file(path, std::ios::binary);
            REQUIRE(file.good());
            file.write(data.data(), static_cast<std::streamsize>(data.size()));
        }
        void Game(const fs::path& directory) {
            Write(directory / "DIPLOMAT.LBX", "diplomat");
            Write(directory / "PATCH13.LBX", "patch");
            Write(directory / "FONTS.LBX", "fonts");
            Write(directory / "BUFFER0.LBX", "pictures");
            Write(directory / "GSTAR.LBX", "stars");
        }
        bool Resolve(const startup::s_startup_options& options, startup::s_application_paths* paths, std::string* error, const startup::s_platform_services* services = nullptr) {
            bool cancelled = false;
            return startup::Resolve_Application_Paths(&options, &context, nullptr, services, paths, &cancelled, error);
        }
    };

    std::vector<fs::path> picker_selections;
    size_t picker_calls = 0;
    startup::e_picker_result Pick_(const std::string&, fs::path* selected, std::string*) {
        if (picker_calls >= picker_selections.size()) return startup::PICKER_CANCELLED;
        *selected = picker_selections[picker_calls++];
        return startup::PICKER_SELECTED;
    }
} // namespace

TEST_CASE("three roots resolve without changing cwd or creating user directories") {
    s_fixture fixture;
    fixture.Game(fixture.root / "original");
    startup::s_startup_options options;
    options.game_directory = file_io::Text(fixture.root / "original");
    startup::s_application_paths paths;
    std::string error;
    const auto cwd = fs::current_path();
    REQUIRE(fixture.Resolve(options, &paths, &error));
    CHECK(paths.resources_directory == fixture.context.executable_directory / "data");
    CHECK(paths.game_directory == fixture.root / "original");
    CHECK(paths.writable_directory == fixture.context.user_directory);
    CHECK_FALSE(paths.portable);
    CHECK_FALSE(fs::exists(fixture.context.user_directory));
    CHECK(fs::current_path() == cwd);
    REQUIRE(startup::Prepare_Writable_Directory(&paths, &error));
    CHECK(fs::is_directory(paths.writable_directory / "saves"));
    CHECK_FALSE(fs::exists(paths.writable_directory / "cache"));
    CHECK_FALSE(fs::exists(paths.resources_directory / "saves"));
}

TEST_CASE("co-located game selects portable and forced user mode remains compact") {
    s_fixture fixture;
    fixture.Game(fixture.context.executable_directory);
    startup::s_startup_options options;
    startup::s_application_paths paths;
    std::string error;
    REQUIRE(fixture.Resolve(options, &paths, &error));
    CHECK(paths.portable);
    CHECK(paths.writable_directory == fixture.context.executable_directory);
    fs::path output;
    REQUIRE(startup::Prepare_Portable_Output_Directory(paths, "", &output, &error));
    CHECK(output == paths.writable_directory);
    REQUIRE(startup::Prepare_Portable_Output_Directory(paths, "data", &output, &error));
    CHECK(output == paths.resources_directory);
    options.path_mode = "user";
    REQUIRE(fixture.Resolve(options, &paths, &error));
    CHECK_FALSE(paths.portable);
    CHECK(paths.writable_directory == fixture.context.user_directory);
}

TEST_CASE("portable state stays beside the executable with an external data-dir") {
    s_fixture fixture;
    fixture.Game(fixture.context.executable_directory);
    const auto local_data = fixture.context.executable_directory / "data";
    const auto shared_data = fixture.root / "shared";
    fs::rename(local_data, shared_data);
    startup::s_startup_options options;
    options.data_directory = file_io::Text(shared_data);
    startup::s_application_paths paths;
    std::string error;
    REQUIRE(fixture.Resolve(options, &paths, &error));
    CHECK(paths.portable);
    CHECK(paths.resources_directory == shared_data);
    CHECK_FALSE(fs::exists(local_data));
    REQUIRE(startup::Prepare_Writable_Directory(&paths, &error));
    CHECK_FALSE(fs::exists(local_data));
    fs::path output;
    REQUIRE(startup::Prepare_Portable_Output_Directory(paths, "data", &output, &error));
    CHECK(output == local_data);
    CHECK(fs::is_directory(local_data));
    CHECK_FALSE(fs::exists(paths.writable_directory / "cache"));
    CHECK_FALSE(fs::exists(paths.writable_directory / "saves"));
}

TEST_CASE("portable output uses only relative paths and reserves the resource tree") {
    s_fixture fixture;
    fixture.Game(fixture.context.executable_directory);
    startup::s_startup_options options;
    startup::s_application_paths paths;
    std::string error;
    REQUIRE(fixture.Resolve(options, &paths, &error));
    fs::path output;
    for (const char* subdir : {"../other", "/other", "C:/other", "other\\nested", "other/../data", "other/.", "data.", "data/custom"}) {
        CAPTURE(subdir);
        CHECK_FALSE(startup::Prepare_Portable_Output_Directory(paths, subdir, &output, &error));
    }
    CHECK_FALSE(fs::exists(paths.writable_directory / "other"));
    CHECK_FALSE(fs::exists(paths.resources_directory / "custom"));
    REQUIRE(startup::Prepare_Portable_Output_Directory(paths, "other/nested", &output, &error));
    CHECK(output == paths.writable_directory / "other/nested");
    CHECK(fs::is_directory(output));
}

TEST_CASE("a CD fallback to the same directory does not prevent portable startup") {
    s_fixture fixture;
    const auto& game = fixture.context.executable_directory;
    fixture.Game(game);
    fs::create_directory(game / "subdir");
    std::vector<std::string> paths = {".", "./", "subdir/..", file_io::Text(game)};
#if defined(_WIN32)
    paths.push_back(".\\"); // Steam's Windows ORIONCD.INI.
#else
    const auto alias = fixture.root / "cd-alias";
    fs::create_directory_symlink(game, alias);
    paths.push_back(file_io::Text(alias));
#endif
    for (const auto& cd_path : paths) {
        CAPTURE(cd_path);
        fixture.Write(game / "ORIONCD.INI", cd_path + "\r\n");
        startup::s_startup_options options;
        startup::s_application_paths resolved;
        std::string error;
        const bool ok = fixture.Resolve(options, &resolved, &error);
        INFO(error);
        CHECK(ok);
        CHECK(resolved.portable);
        CHECK(resolved.writable_directory == game);
        CHECK(resolved.legacy_cd_directory.empty());
    }
}

TEST_CASE("explicit auto mode ignores environment overrides but honors packaging markers") {
    s_fixture fixture;
    fixture.Game(fixture.context.executable_directory);
    REQUIRE(SDL_SetEnvironmentVariable(SDL_GetEnvironment(), "ORION2RE_PATH_MODE", "user", true));
    startup::s_startup_options options;
    startup::s_application_paths paths;
    std::string error;
    REQUIRE(fixture.Resolve(options, &paths, &error));
    CHECK_FALSE(paths.portable);
    options.path_mode_selected = true;
    REQUIRE(fixture.Resolve(options, &paths, &error));
    CHECK(paths.portable);
    fixture.Write(fixture.context.executable_directory / "user-data", "");
    REQUIRE(fixture.Resolve(options, &paths, &error));
    CHECK_FALSE(paths.portable);
    options.path_mode = "portable";
    REQUIRE(fixture.Resolve(options, &paths, &error));
    CHECK(paths.portable);
}

TEST_CASE("explicit resource and writable roots work without adjacent data") {
    s_fixture fixture;
    fixture.Game(fixture.root / "original");
    fixture.Write(fixture.root / "shared/base.zip", "marker");
    fs::remove(fixture.context.executable_directory / "data/base.zip");
    startup::s_startup_options options;
    options.game_directory = file_io::Text(fixture.root / "original");
    options.data_directory = file_io::Text(fixture.root / "shared");
    options.writable_directory = file_io::Text(fixture.root / "custom");
    startup::s_application_paths paths;
    std::string error;
    REQUIRE(fixture.Resolve(options, &paths, &error));
    CHECK(paths.resources_directory == fixture.root / "shared");
    CHECK(paths.writable_directory == fixture.root / "custom");
    options.writable_directory = file_io::Text(fixture.root / "shared/nested");
    CHECK_FALSE(fixture.Resolve(options, &paths, &error));
    options.writable_directory = file_io::Text(fixture.root / "original/user");
    CHECK_FALSE(fixture.Resolve(options, &paths, &error));
    options.game_directory = file_io::Text(fixture.root / "missing");
    CHECK_FALSE(fixture.Resolve(options, &paths, &error));
    CHECK(error.find("game-dir") != std::string::npos);
}

TEST_CASE("bundle resources require user mode even with co-located assets") {
    s_fixture fixture;
    fixture.Game(fixture.context.executable_directory);
    fixture.context.bundle_directory = fixture.root / "App.app";
    const auto resources = fixture.context.bundle_directory / "Contents/Resources/data";
    fixture.Write(resources / "base.zip", "bundle");
    startup::s_startup_options options;
    startup::s_application_paths paths;
    std::string error;
    REQUIRE(fixture.Resolve(options, &paths, &error));
    CHECK_FALSE(paths.portable);
    CHECK(paths.resources_directory == resources);
    options.writable_directory = file_io::Text(fixture.context.bundle_directory / "Contents/Resources/user");
    CHECK_FALSE(fixture.Resolve(options, &paths, &error));
    CHECK(error.find("outside the application bundle") != std::string::npos);
    options.writable_directory.clear();
    options.path_mode = "portable";
    CHECK_FALSE(fixture.Resolve(options, &paths, &error));
}

#if !defined(_WIN32)
TEST_CASE("portable state folders and their data parent cannot be aliases") {
    s_fixture fixture;
    fixture.Game(fixture.context.executable_directory);
    const auto data = fixture.context.executable_directory / "data";
    startup::s_startup_options options;
    startup::s_application_paths paths;
    std::string error;
    REQUIRE(fixture.Resolve(options, &paths, &error));
    fs::path output;
    for (const auto* name : {"saves", "logs", "crashes"}) {
        CAPTURE(name);
        fs::create_directory_symlink(data, data / name);
        CHECK(startup::Prepare_Portable_Output_Directory(paths, "", &output, &error));
        CHECK_FALSE(startup::Prepare_Portable_Output_Directory(paths, "data", &output, &error));
        CHECK(error.find("aliased") != std::string::npos);
        fs::remove(data / name);
    }
    const auto shared = fixture.root / "shared";
    fs::rename(data, shared);
    fs::create_directory_symlink(shared, data);
    REQUIRE(fixture.Resolve(options, &paths, &error));
    CHECK_FALSE(startup::Prepare_Portable_Output_Directory(paths, "data", &output, &error));
    CHECK(error.find("aliased") != std::string::npos);
}

TEST_CASE("user output subdirectories cannot point into distributed resources") {
    s_fixture fixture;
    fixture.Game(fixture.context.executable_directory);
    fs::create_directory(fixture.context.user_directory);
    fs::create_directory_symlink(fixture.context.executable_directory / "data", fixture.context.user_directory / "logs");
    startup::s_startup_options options;
    options.path_mode = "user";
    startup::s_application_paths paths;
    std::string error;
    CHECK_FALSE(fixture.Resolve(options, &paths, &error));
    CHECK(error.find("overlaps") != std::string::npos);
}
#endif

TEST_CASE("broken resources fail before the picker and before creating user files") {
    s_fixture fixture;
    startup::s_startup_options options;
    startup::s_application_paths paths;
    const startup::s_platform_services services = {nullptr, Pick_};
    picker_selections = {fixture.root / "should not be selected"};
    picker_calls = 0;
    bool cancelled = false;
    std::string error;
    CHECK_FALSE(startup::Resolve_Application_Paths(&options, &fixture.context, nullptr, &services, &paths, &cancelled,
        &error, [](const char*) { return false; }));
    CHECK(error.find("base.zip") != std::string::npos);
    CHECK(picker_calls == 0);
    CHECK_FALSE(fs::exists(fixture.context.user_directory));
}

TEST_CASE("game location JSON round trips Unicode replaces atomically and rejects malformed input") {
    s_fixture fixture;
    fixture.context.user_directory = fixture.root / file_io::Path("用户 é");
    const auto game = fixture.root / file_io::Path("Games/Orion 日本");
    fs::create_directories(fixture.context.user_directory);
    std::string error;
    REQUIRE(startup::Save_Game_Location(fixture.context.user_directory, game, &error));
    fs::path found;
    REQUIRE(startup::Load_Game_Location(fixture.context.user_directory, &found));
    CHECK(found == game);
    REQUIRE(startup::Save_Game_Location(fixture.context.user_directory, fixture.root / "other", &error));
    REQUIRE(startup::Load_Game_Location(fixture.context.user_directory, &found));
    CHECK(found == fixture.root / "other");
    for (const char* text : {"{", "{}", "{\"version\":2}", "{\"version\":1,\"original_game_directory\":\"relative\"}"}) {
        fixture.Write(fixture.context.user_directory / "paths.json", text);
        CHECK_FALSE(startup::Load_Game_Location(fixture.context.user_directory, &found));
    }
    CHECK_FALSE(startup::Save_Game_Location(fixture.context.user_directory, "relative", &error));
}

TEST_CASE("remembered game skips discovery and no-dialog does not create files") {
    s_fixture fixture;
    fixture.Game(fixture.root / "original");
    fs::create_directories(fixture.context.user_directory);
    std::string error;
    REQUIRE(startup::Save_Game_Location(fixture.context.user_directory, fixture.root / "original", &error));
    startup::s_startup_options options;
    options.no_dialog = true;
    startup::s_application_paths paths;
    REQUIRE(fixture.Resolve(options, &paths, &error));
    CHECK(paths.game_source == "remembered");
    fs::remove_all(fixture.root / "original");
    CHECK_FALSE(fixture.Resolve(options, &paths, &error));
    CHECK(error.find("game-dir") != std::string::npos);
    CHECK_FALSE(fs::exists(fixture.context.user_directory / "saves"));
}

TEST_CASE("platform install roots are collected only for fallback discovery") {
    s_fixture fixture;
    static int collection_calls = 0;
    collection_calls = 0;
    const startup::s_platform_services services = {nullptr, Pick_, [](const std::string&) { return true; }, [](startup::s_platform_context*) { ++collection_calls; }};
    startup::s_startup_options options;
    options.no_dialog = true;
    startup::s_application_paths paths;
    const auto original = fixture.root / "original";
    std::string error;

    SUBCASE("explicit selection") {
        fixture.Game(original);
        options.game_directory = file_io::Text(original);
        REQUIRE(fixture.Resolve(options, &paths, &error, &services));
        CHECK(paths.game_source == "command line");
        CHECK(collection_calls == 0);
    }
    SUBCASE("beside executable") {
        fixture.Game(fixture.context.executable_directory);
        REQUIRE(fixture.Resolve(options, &paths, &error, &services));
        CHECK(paths.game_source == "beside executable");
        CHECK(collection_calls == 0);
    }
    SUBCASE("remembered location becomes unusable") {
        const auto replacement = fixture.root / "replacement";
        fixture.Game(original);
        fixture.Game(original / "game");
        fixture.Game(replacement);
        fs::create_directories(fixture.context.user_directory);
        REQUIRE(startup::Save_Game_Location(fixture.context.user_directory, original, &error));
        REQUIRE(fixture.Resolve(options, &paths, &error, &services));
        CHECK(paths.game_source == "remembered");
        CHECK(paths.game_directory == original);
        CHECK_FALSE(paths.remember_game);
        CHECK(collection_calls == 0);

        REQUIRE(fs::remove(original / "BUFFER0.LBX"));
        options.no_dialog = false;
        picker_selections = {replacement};
        picker_calls = 0;
        REQUIRE(fixture.Resolve(options, &paths, &error, &services));
        CHECK(collection_calls == 1);
        CHECK(picker_calls == 1);
        CHECK(paths.game_source == "user selection");
        CHECK(paths.game_directory == replacement);
        CHECK(paths.remember_game);

        REQUIRE(startup::Save_Game_Location(paths.writable_directory, paths.game_directory, &error));
        REQUIRE(fixture.Resolve(options, &paths, &error, &services));
        CHECK(paths.game_source == "remembered");
        CHECK(paths.game_directory == replacement);
        CHECK(collection_calls == 1);
        CHECK(picker_calls == 1);
    }
}

TEST_CASE("fingerprints hash two files as a profile and distinguish unknown from missing") {
    s_fixture fixture;
    const auto game = fixture.root / "original";
    fixture.Game(game);
    const std::string patch = orion2re::crypto::sha256_hex("patch");
    const std::string fonts = orion2re::crypto::sha256_hex("fonts");
    auto check = startup::Validate_Game(game, {{"test profile", patch.c_str(), fonts.c_str()}});
    CHECK(check.usable);
    CHECK(check.profile == "test profile");
    fixture.Write(game / "FONTS.LBX", "different");
    check = startup::Validate_Game(game, {{"test profile", patch.c_str(), fonts.c_str()}});
    CHECK(check.usable);
    CHECK(check.profile.empty());
    fs::remove(game / "PATCH13.LBX");
    check = startup::Validate_Game(game);
    CHECK_FALSE(check.usable);
    CHECK(check.diagnostic.find("PATCH13") != std::string::npos);
}

TEST_CASE("Steam secondary library and macOS bundle layouts are shared across hosts") {
    s_fixture fixture;
    const auto steam = fixture.root / "Steam";
    const auto library = fixture.root / "second";
    fixture.context.steam_roots.push_back(steam);
    std::string escaped;
    for (char ch : file_io::Text(library)) {
        if (ch == '\\') escaped += '\\';
        escaped += ch;
    }
    fixture.Write(steam / "steamapps/libraryfolders.vdf", "// comment\n\"libraryfolders\" { \"1\" { \"path\" \"" + escaped + "\" } }");
    fixture.Write(library / "steamapps/appmanifest_410980.acf", "\"AppState\" { \"installdir\" \"Custom\" }");
    const auto expected = library / "steamapps/common/Custom/Master Of Orion 2.app/Contents/Resources/Master Of Orion 2.boxer/C.harddisk";
    fixture.Game(expected);
    auto candidates = startup::Discover_Games(&fixture.context, {{"Steam", startup::Collect_Steam_Candidates}});
    REQUIRE(candidates.size() == 1);
    CHECK(candidates[0].directory == expected);
    fixture.Write(library / "steamapps/appmanifest_410980.acf", "\"AppState\" { \"installdir\" \"../escape\" }");
    CHECK(startup::Discover_Games(&fixture.context, {{"Steam", startup::Collect_Steam_Candidates}}).empty());
}

TEST_CASE("auto-discovery prefers a recognized sibling layout without changing explicit selection") {
    s_fixture fixture;
    const auto folder = fixture.root / "MOO2";
    fixture.Game(folder);
    fixture.Game(folder / "game");
    fixture.Write(folder / "PATCH13.LBX", "unrecognized");
    fixture.context.game_roots = {{folder, "fixture"}, {folder / "game", "duplicate"}};
    const std::string patch = orion2re::crypto::sha256_hex("patch");
    const std::string fonts = orion2re::crypto::sha256_hex("fonts");
    const auto found = startup::Discover_Games(&fixture.context, {{"GOG", startup::Collect_Gog_Candidates}},
        {{"fixture", patch.c_str(), fonts.c_str()}});
    REQUIRE(found.size() == 1);
    CHECK(found[0].directory == folder / "game");
    CHECK(found[0].validation.profile == "fixture");
    fs::path explicit_game;
    startup::s_game_validation explicit_check;
    REQUIRE(startup::Resolve_Game_Layout(folder, &explicit_game, &explicit_check));
    CHECK(explicit_game == folder);
}

TEST_CASE("native platform context is read-only and uses an absolute executable directory") {
    startup::s_platform_context context;
    std::string error;
    const auto* services = startup::Native_Platform_Services();
    REQUIRE(services->get_context(&context, &error));
    CHECK(context.executable_directory.is_absolute());
    CHECK(fs::is_directory(context.executable_directory));
    CHECK(services->pick_game != nullptr);
#if defined(_WIN32)
    CHECK(context.steam_roots.empty());
    CHECK(context.game_roots.empty());
    CHECK(services->collect_install_roots != nullptr);
#endif
}

TEST_CASE("UTF-8 file boundary supports binary data and exclusive creation on every platform") {
    s_fixture fixture;
    const auto path = fixture.root / file_io::Path("日本 é/file.bin");
    fs::create_directories(path.parent_path());
    const auto text = file_io::Text(path);
    FILE* file = file_io::Open(text.c_str(), "wbx");
    REQUIRE(file != nullptr);
    const char bytes[] = {'a', '\0', 'z'};
    REQUIRE(fwrite(bytes, 1, sizeof(bytes), file) == sizeof(bytes));
    REQUIRE(fclose(file) == 0);
    CHECK(file_io::Open(text.c_str(), "wbx") == nullptr);
    file = file_io::Open(text.c_str(), "rb");
    REQUIRE(file != nullptr);
    char actual[sizeof(bytes)] = {};
    CHECK(fread(actual, 1, sizeof(actual), file) == sizeof(actual));
    CHECK(memcmp(actual, bytes, sizeof(bytes)) == 0);
    CHECK(fclose(file) == 0);
    CHECK(file_io::Remove(text.c_str()) == 0);
    CHECK_FALSE(fs::exists(path));
}

TEST_CASE("picker retries invalid folders remembers valid selections and cancels without writes") {
    s_fixture fixture;
    fixture.Game(fixture.root / "chosen");
    picker_selections = {fixture.root / "invalid", fixture.root / "chosen"};
    picker_calls = 0;
    const startup::s_platform_services services = {nullptr, Pick_, [](const std::string&) { return true; }};
    startup::s_startup_options options;
    startup::s_application_paths paths;
    bool cancelled = false;
    std::string error;
    REQUIRE(startup::Resolve_Application_Paths(&options, &fixture.context, nullptr, &services, &paths, &cancelled, &error));
    CHECK(picker_calls == 2);
    CHECK(paths.game_directory == fixture.root / "chosen");
    CHECK(paths.remember_game);
    CHECK_FALSE(fs::exists(fixture.context.user_directory));
    picker_selections.clear();
    CHECK_FALSE(startup::Resolve_Application_Paths(&options, &fixture.context, nullptr, &services, &paths, &cancelled, &error));
    CHECK(cancelled);
    options.no_dialog = true;
    picker_calls = 0;
    CHECK_FALSE(startup::Resolve_Application_Paths(&options, &fixture.context, nullptr, &services, &paths, &cancelled, &error));
    CHECK_FALSE(cancelled);
    CHECK(picker_calls == 0);
}

TEST_CASE("case insensitive fingerprints do not accept missing or oversized sample files") {
    s_fixture fixture;
    const auto game = fixture.root / "game";
    fixture.Write(game / "diplomat.lbx", "diplomat");
    fixture.Write(game / "patch13.lbx", "patch");
    fixture.Write(game / "fonts.lbx", "fonts");
    fixture.Write(game / "buffer0.lbx", "pictures");
    fixture.Write(game / "gstar.lbx", "stars");
    CHECK(startup::Validate_Game(game).usable);
    fs::remove(game / "buffer0.lbx");
    CHECK(startup::Validate_Game(game).diagnostic.find("BUFFER0") != std::string::npos);
    fixture.Write(game / "buffer0.lbx", "pictures");
    fixture.Write(game / "fonts.lbx", "");
    CHECK_FALSE(startup::Validate_Game(game).usable);
    fixture.Write(game / "fonts.lbx", std::string(8 * 1024 * 1024 + 1, 'x'));
    CHECK_FALSE(startup::Validate_Game(game).usable);
}

TEST_CASE("legacy CD fallback is explicit and relative to the game directory") {
    s_fixture fixture;
    const auto primary = fixture.root / "original";
    fixture.Write(primary / "PATCH13.LBX", "patch");
    fixture.Write(primary / "FONTS.LBX", "fonts");
    fixture.Write(primary / "DIPLOMAT.LBX", "diplomat");
    fixture.Write(primary / "ORIONCD.INI", "../cd\r\n");
    fixture.Write(fixture.root / "cd/BUFFER0.LBX", "pictures");
    fixture.Write(fixture.root / "cd/GSTAR.LBX", "stars");
    const auto check = startup::Validate_Game(primary);
    CHECK(check.usable);
    CHECK_FALSE(startup::Validate_Game(primary, {}, false).usable);
    CHECK(std::filesystem::equivalent(check.legacy_cd_directory, fixture.root / "cd"));
    startup::s_startup_options options;
    options.game_directory = file_io::Text(primary);
    startup::s_application_paths paths;
    std::string error;
    REQUIRE(fixture.Resolve(options, &paths, &error));
    CHECK(std::filesystem::equivalent(paths.legacy_cd_directory, fixture.root / "cd"));
    options.writable_directory = file_io::Text(fixture.root / "cd/user");
    CHECK_FALSE(fixture.Resolve(options, &paths, &error));
    CHECK(error.find("inside the original game installation") != std::string::npos);
}
