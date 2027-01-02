#include "pch.h"

#include "doctest/doctest.h"
#include "config/config_loader.h"
#include "game/auto_backup.h"
#include "game/file_io.h"
#include "game/savegame.h"
#include "game/user_paths.h"
#include "lua/lua_mod_runtime.h"
#include "../fixtures/game_state.h"

#include <chrono>
#include <filesystem>
#include <fstream>
#include <miniz.h>

namespace {
    namespace fs = std::filesystem;

    struct s_directory_scope {
        fs::path previous = fs::current_path();
        fs::path root = fs::temp_directory_path() / ("orion2re-backup-" + std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()));
        test::s_saved_value<bool> saved_enabled{SAVEGAME::auto_backup};
        test::s_saved_value<bool> saved_names{SAVEGAME::auto_backup_player_names};
        test::s_saved_value<game_origin::s_origin> saved_origin{game_origin::state};

        s_directory_scope() {
            fs::create_directories(root);
            fs::current_path(root);
            user_paths::Shutdown();
        }

        ~s_directory_scope() {
            user_paths::Shutdown();
            fs::current_path(previous);
            std::error_code error;
            fs::remove_all(root, error);
        }
    };

    struct s_config_scope {
        game::s_game& owner;

        ~s_config_scope() {
            orion2re::lua::Shutdown_Lua(owner);
            config::Shutdown_Config_Loader(owner);
            vfs::Shutdown();
        }
    };

    std::vector<uint8_t> Save_(int32_t stardate = 35000) {
        std::ifstream file(SAVEGAME_TEST_DATA_DIR "/savegame_v8.sav", std::ios::binary | std::ios::ate);
        DOCTEST_REQUIRE(file.good());
        const auto size = file.tellg();
        std::vector<uint8_t> bytes(static_cast<size_t>(size));
        file.seekg(0);
        DOCTEST_REQUIRE(file.read(reinterpret_cast<char*>(bytes.data()), size));
        SERIAL::Writer_ date(bytes.data() + 41, 4, "test date overflow");
        date.Write_Int32(stardate);
        SERIAL::Writer_ seed(bytes.data() + 48 + offsetof(s_settings, start_of_game_seed), 4, "test seed overflow");
        seed.Write_Uint32(0x4ac7c6f8);
        return bytes;
    }

    void Check_Zip_(const fs::path& path, const std::vector<uint8_t>& expected) {
        mz_zip_archive archive = {};
        DOCTEST_REQUIRE(mz_zip_reader_init_file(&archive, path.string().c_str(), 0));
        DOCTEST_CHECK(mz_zip_reader_get_num_files(&archive) == 1);
        mz_zip_archive_file_stat entry = {};
        DOCTEST_REQUIRE(mz_zip_reader_file_stat(&archive, 0, &entry));
        DOCTEST_CHECK(std::string(entry.m_filename) == "SAVE10.GAM");
        DOCTEST_CHECK(entry.m_uncomp_size == expected.size());
        DOCTEST_CHECK(entry.m_comp_size < entry.m_uncomp_size);
        std::vector<uint8_t> actual(expected.size());
        DOCTEST_CHECK(mz_zip_reader_extract_to_mem(&archive, 0, actual.data(), actual.size(), 0));
        DOCTEST_CHECK(actual == expected);
        DOCTEST_CHECK(mz_zip_reader_end(&archive));
    }

    size_t Files_(const fs::path& path) {
        return static_cast<size_t>(std::distance(fs::directory_iterator(path), fs::directory_iterator()));
    }
} // namespace

DOCTEST_TEST_CASE("origin captures only original human names with bounded ASCII cleanup") {
    s_player players[MAX_PLAYERS] = {};
    players[0].objectives = PLAYER_OBJECTIVE_HUMAN;
    players[1].objectives = PLAYER_OBJECTIVE_HUMAN;
    strlcpy(players[0].name, "IR", sizeof(players[0].name));
    strlcpy(players[1].name, "Tom", sizeof(players[1].name));
    auto origin = game_origin::Capture(players, MAX_PLAYERS, {2026, 11, 29});
    DOCTEST_CHECK(std::string(origin.player_names) == "_ir_tom");
    players[0].objectives = PLAYER_OBJECTIVE_ECOLOGIST;
    DOCTEST_CHECK(std::string(origin.player_names) == "_ir_tom");

    strlcpy(players[1].name, "../A B-9_\xE9", sizeof(players[1].name));
    players[2].objectives = PLAYER_OBJECTIVE_HUMAN;
    strlcpy(players[2].name, "../!", sizeof(players[2].name));
    origin = game_origin::Capture(players, MAX_PLAYERS, {2026, 11, 29});
    DOCTEST_CHECK(std::string(origin.player_names) == "_ab9__player3");
    for (auto& player : players) {
        player.objectives = PLAYER_OBJECTIVE_HUMAN;
        memset(player.name, 'X', sizeof(player.name));
    }
    origin = game_origin::Capture(players, MAX_PLAYERS, {2026, 11, 29});
    DOCTEST_CHECK(strlen(origin.player_names) == 160);
    DOCTEST_CHECK(origin.player_names[160] == '\0');
}

DOCTEST_TEST_CASE("origin validates dates and serialized names without changing state on failure") {
    DOCTEST_CHECK(game_origin::Valid_Date({2000, 2, 29}));
    DOCTEST_CHECK_FALSE(game_origin::Valid_Date({2100, 2, 29}));
    DOCTEST_CHECK_FALSE(game_origin::Valid_Date({2026, 4, 31}));
    DOCTEST_CHECK_FALSE(game_origin::Valid_Date({2026, 13, 1}));
    DOCTEST_CHECK_FALSE(game_origin::Valid_Date({}));
    DOCTEST_CHECK(game_origin::Valid_Date(game_origin::Local_Date()));
    game_origin::s_origin origin;
    origin.date = {2026, 11, 29};
    strlcpy(origin.player_names, "_ir_tom", sizeof(origin.player_names));
    uint8_t bytes[game_origin::SERIALIZED_SIZE];
    SERIAL::Writer_ writer(bytes, sizeof(bytes), "test origin overflow");
    game_origin::Write(&writer, &origin);
    DOCTEST_CHECK(writer.Length() == sizeof(bytes));
    for (int invalid = 0; invalid < 5; ++invalid) {
        auto changed = std::vector<uint8_t>(bytes, bytes + sizeof(bytes));
        uint32_t size = changed.size();
        if (invalid == 1) changed[2] = 13;
        if (invalid == 2) changed[5] = '/';
        if (invalid == 3) changed.back() = 'x';
        if (invalid == 4) --size;
        game_origin::s_origin parsed;
        parsed.date = {1999, 1, 2};
        SERIAL::Reader_ reader(changed.data(), size, "test origin underflow", true);
        DOCTEST_CHECK(game_origin::Read(&reader, &parsed) == (invalid == 0));
        DOCTEST_CHECK(parsed.date.year == (invalid == 0 ? 2026 : 1999));
    }
}

DOCTEST_TEST_CASE("auto-backup uses saved identity and turn with exact single-entry ZIP contents") {
    s_directory_scope scope;
    auto bytes = Save_();
    std::string error;
    DOCTEST_REQUIRE(auto_backup::Write("data/saves", {2026, 11, 29}, bytes.data(), bytes.size(), false, &error));
    const fs::path folder = "data/saves/2026_11_29_4ac7c6f8";
    Check_Zip_(folder / "2026_11_29_000.zip", bytes);
    DOCTEST_CHECK(Files_(folder) == 1);
    DOCTEST_REQUIRE(auto_backup::Write("data/saves", {2026, 11, 29}, bytes.data(), bytes.size(), false, &error));
    DOCTEST_CHECK(Files_(folder) == 1);
    bytes[5] ^= 1;
    DOCTEST_REQUIRE(auto_backup::Write("data/saves", {2026, 11, 29}, bytes.data(), bytes.size(), false, &error));
    Check_Zip_(folder / "2026_11_29_000_002.zip", bytes);
    DOCTEST_REQUIRE(auto_backup::Write("data/saves", {2026, 11, 29}, bytes.data(), bytes.size(), false, &error));
    DOCTEST_CHECK(Files_(folder) == 2);

    // The saved identity wins over runtime settings; the saved stardate sets the turn.
    test::s_saved_value settings{MOX::settings};
    test::s_saved_value origin{game_origin::state};
    MOX::settings.start_of_game_seed = 123;
    game_origin::state.date = {2030, 1, 1};
    DOCTEST_REQUIRE(auto_backup::Write("data/saves", {2026, 11, 30}, bytes.data(), bytes.size(), true, &error));
    Check_Zip_("data/saves/2026_11_29_4ac7c6f8_ir_tom/2026_11_30_000.zip", bytes);
    for (const auto& turn : {std::pair{35001, "2027_01_01_001.zip"},
             std::pair{35999, "2027_01_01_999.zip"},
             std::pair{36000, "2027_01_01_1000.zip"}}) {
        bytes = Save_(turn.first);
        DOCTEST_REQUIRE(auto_backup::Write("data/saves", {2027, 1, 1}, bytes.data(), bytes.size(), false, &error));
        Check_Zip_(folder / turn.second, bytes);
    }
}

DOCTEST_TEST_CASE("backup metadata accepts released v8 and keyed v9 headers without decoding world records") {
    s_directory_scope scope;
    auto bytes = Save_();
    std::string error;
    for (uint16_t version : {7, 8, 9, 10}) {
        SERIAL::Writer_ header(bytes.data() + 46, sizeof(uint16_t), "test version overflow");
        header.Write_Uint16(version);
        const bool saved = auto_backup::Write("data/saves", {2026, 11, 29}, bytes.data(), bytes.size(), false, &error);
        DOCTEST_CHECK(saved == (version == 8 || version == 9));
    }
}

DOCTEST_TEST_CASE("auto-backup rejects invalid sources and preserves corrupt existing archives") {
    s_directory_scope scope;
    auto bytes = Save_();
    std::string error;
    DOCTEST_CHECK_FALSE(auto_backup::Write("data/saves", {}, bytes.data(), bytes.size(), false, &error));
    DOCTEST_CHECK_FALSE(auto_backup::Write("data/saves", {2026, 11, 29}, bytes.data(), 10, false, &error));
    DOCTEST_CHECK_FALSE(auto_backup::Write("data/saves", {2026, 11, 29}, bytes.data(), bytes.size() - 1, false, &error));
    bytes.push_back(0);
    DOCTEST_CHECK_FALSE(auto_backup::Write("data/saves", {2026, 11, 29}, bytes.data(), bytes.size(), false, &error));
    bytes.pop_back();
    DOCTEST_CHECK_FALSE(fs::exists("data/saves"));
    fs::create_directories("data/saves/2026_11_29_4ac7c6f8");
    const fs::path existing = "data/saves/2026_11_29_4ac7c6f8/2026_11_29_000.zip";
    std::ofstream(existing) << "corrupt archive";
    DOCTEST_REQUIRE(auto_backup::Write("data/saves", {2026, 11, 29}, bytes.data(), bytes.size(), false, &error));
    DOCTEST_CHECK(fs::file_size(existing) == strlen("corrupt archive"));
    Check_Zip_("data/saves/2026_11_29_4ac7c6f8/2026_11_29_000_002.zip", bytes);
    std::ofstream("blocked") << "not a directory";
    DOCTEST_CHECK_FALSE(auto_backup::Write("blocked/saves", {2026, 11, 29}, bytes.data(), bytes.size(), false, &error));
    DOCTEST_CHECK_FALSE(error.empty());
}

DOCTEST_TEST_CASE("autosave integration honors local preferences and keeps backup errors nonfatal") {
    s_directory_scope scope;
    fs::create_directories("session");
    user_paths::Set_Session_Directory((scope.root / "session").string());
    DOCTEST_CHECK(user_paths::Save_Backup_Directory() == (scope.root / "session").string() + "/saves/");
    const auto bytes = Save_();
    SAVEGAME::auto_backup = false;
    SAVEGAME::auto_backup_player_names = true;
    DOCTEST_REQUIRE(FILEDEF::Write_Autosave(bytes.data(), bytes.size()));
    DOCTEST_CHECK(fs::exists("session/SAVE10.GAM"));
    DOCTEST_CHECK_FALSE(fs::exists("session/saves"));
    SAVEGAME::auto_backup = true;
    DOCTEST_REQUIRE(FILEDEF::Write_Autosave(bytes.data(), bytes.size()));
    const auto today = game_origin::Local_Date();
    char filename[64];
    snprintf(filename, sizeof(filename), "%04u_%02u_%02u_000.zip", static_cast<unsigned>(today.year), static_cast<unsigned>(today.month), static_cast<unsigned>(today.day));
    Check_Zip_(fs::path("session/saves/2026_11_29_4ac7c6f8_ir_tom") / filename, bytes);
    const char invalid[] = "invalid serialized save";
    DOCTEST_CHECK(FILEDEF::Write_Autosave(invalid, sizeof(invalid)));
    fs::remove_all("session/saves");
    std::ofstream("session/saves") << "blocked";
    DOCTEST_CHECK(FILEDEF::Write_Autosave(bytes.data(), bytes.size()));
    fs::remove("session/SAVE10.GAM");
    fs::create_directory("session/SAVE10.GAM");
    DOCTEST_CHECK_FALSE(FILEDEF::Write_Autosave(bytes.data(), bytes.size()));
}

DOCTEST_TEST_CASE("portable autosave keeps the save slot beside the executable with either backup layout") {
    s_directory_scope scope;
    test::s_local_game fixture;
    auto& owner = fixture.owner;
    s_config_scope config_scope{owner};
    DOCTEST_REQUIRE(vfs::Init(SAVEGAME_TEST_DATA_DIR));
    config::s_effective_config effective;
    config::s_cfg_diagnostic diagnostic;
    bool loaded = false;
    DOCTEST_INFO(diagnostic.message);
    DOCTEST_REQUIRE(config::Load_Startup_Config(owner, "orion2re.cfg", "base_game", &effective, &loaded, &diagnostic));

    fixture.world.rules.start_of_game_seed = 0x4ac7c6f8;
    for (uint32_t slot = 0; slot < fixture.world.leaders.size(); ++slot) {
        fixture.world.leaders[slot].id = game::id_leader{slot};
    }
    game_origin::state = {{2026, 11, 29}, {}};
    std::vector<uint8_t> bytes(SAVEGAME::BUFFER_CAPACITY);
    SERIAL::Writer_ writer(bytes.data(), bytes.size(), "test autosave overflow");
    constexpr char description[sizeof(SAVEGAME::s_metadata::description)] = "(Auto Save)";
    std::string error;
    DOCTEST_INFO(error);
    DOCTEST_REQUIRE(SAVEGAME::Write_Game(owner, game::s_session_state{}, MOX::settings,
        game_origin::state, &writer, description, 123, &error));
    bytes.resize(writer.Length());

    const auto root = file_io::Text(scope.root);
    user_paths::Init_Compact(root, root, true);
    SAVEGAME::auto_backup = true;
    SAVEGAME::auto_backup_player_names = false;
    DOCTEST_REQUIRE(FILEDEF::Write_Autosave(bytes.data(), bytes.size()));
    DOCTEST_CHECK(fs::is_regular_file("SAVE10.GAM"));
    const fs::path folder = "saves/2026_11_29_4ac7c6f8";
    DOCTEST_REQUIRE(fs::is_directory(folder));
    DOCTEST_REQUIRE(Files_(folder) == 1);
    Check_Zip_(fs::directory_iterator(folder)->path(), bytes);
    DOCTEST_CHECK_FALSE(fs::exists("data/saves"));
    user_paths::Set_Portable_Output_Directory(file_io::Text(scope.root / "data"));
    DOCTEST_REQUIRE(FILEDEF::Write_Autosave(bytes.data(), bytes.size()));
    const auto configured_folder = "data" / folder;
    DOCTEST_REQUIRE(fs::is_directory(configured_folder));
    DOCTEST_REQUIRE(Files_(configured_folder) == 1);
    Check_Zip_(fs::directory_iterator(configured_folder)->path(), bytes);
    DOCTEST_CHECK_FALSE(fs::exists("data/SAVE10.GAM"));
}

#if !defined(_WIN32)
DOCTEST_TEST_CASE("dangling symlinks occupy backup names without being followed or replaced") {
    s_directory_scope scope;
    const auto bytes = Save_();
    fs::create_directories("data/saves/2026_11_29_4ac7c6f8");
    const fs::path path = "data/saves/2026_11_29_4ac7c6f8/2026_11_29_000.zip";
    fs::create_symlink("missing.zip", path);
    std::string error;
    DOCTEST_REQUIRE(auto_backup::Write("data/saves", {2026, 11, 29}, bytes.data(), bytes.size(), false, &error));
    DOCTEST_CHECK(fs::is_symlink(fs::symlink_status(path)));
    Check_Zip_("data/saves/2026_11_29_4ac7c6f8/2026_11_29_000_002.zip", bytes);
}
#endif
