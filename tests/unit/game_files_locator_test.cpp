#include "pch.h"

#include <chrono>
#include <filesystem>
#include <fstream>
#include <string_view>

#include "doctest/doctest.h"
#include "game_files_locator.h"

namespace {
    namespace fs = std::filesystem;

    struct s_locator_fixture {
        fs::path root;

        s_locator_fixture() {
            root = fs::temp_directory_path() / ("orion2re-locator-" +
                std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()));
            std::error_code error;
            fs::create_directories(root, error);
            root = fs::canonical(root, error);
            DOCTEST_REQUIRE(!error);
        }

        ~s_locator_fixture() {
            std::error_code error;
            fs::remove_all(root, error);
        }

        fs::path Path(const char* relative) const { return root / relative; }
    };

    void Write_File_(const fs::path& path, const char* contents = "x") {
        std::error_code error;
        fs::create_directories(path.parent_path(), error);
        std::ofstream output(path, std::ios::binary);
        DOCTEST_REQUIRE(output.good());
        output << contents;
    }

    // For contents that may hold NUL bytes.
    void Write_File_(const fs::path& path, const char* contents, size_t size) {
        std::error_code error;
        fs::create_directories(path.parent_path(), error);
        std::ofstream output(path, std::ios::binary);
        DOCTEST_REQUIRE(output.good());
        output.write(contents, static_cast<std::streamsize>(size));
    }

    void Make_Game_Files_(const fs::path& directory, const char* diplomat = "DIPLOMAT.LBX",
                          const char* patch = "PATCH13.LBX") {
        Write_File_(directory / diplomat);
        if (patch != nullptr) Write_File_(directory / patch);
    }

    std::string Utf8_(const fs::path& path) {
        const auto text = path.u8string();
        return std::string(text.begin(), text.end());
    }

    // Steam text files treat a backslash as an escape, so Windows paths need them doubled.
    std::string Vdf_Escaped_(const std::string& text) {
        std::string escaped;
        for (const char c : text) {
            if (c == '\\') escaped += '\\';
            escaped += c;
        }
        return escaped;
    }

    const char* const k_steam_game = "Master of Orion 2/Master Of Orion 2.app/Contents/Resources/"
                                     "Master Of Orion 2.boxer/C.harddisk";

    bool Find_(const fs::path& selection, fs::path* found, std::string* missing = nullptr) {
        std::string directory;
        std::string missing_file;
        const bool ok = startup::Find_Game_Files_In(Utf8_(selection), &directory, &missing_file);
        if (found != nullptr) *found = fs::path(std::u8string(directory.begin(), directory.end()));
        if (missing != nullptr) *missing = missing_file;
        return ok;
    }

    bool Discover_(const startup::s_game_files_roots& roots, fs::path* found) {
        std::string directory;
        const bool ok = startup::Discover_Game_Files(roots, &directory);
        if (found != nullptr) *found = fs::path(std::u8string(directory.begin(), directory.end()));
        return ok;
    }

    void Make_Steam_Library_(const fs::path& library, const char* installdir = "Master of Orion 2") {
        Make_Game_Files_(library / "steamapps/common" / installdir /
                         "Master Of Orion 2.app/Contents/Resources/Master Of Orion 2.boxer/C.harddisk");
    }
} // namespace

TEST_CASE_FIXTURE(s_locator_fixture, "Is_Game_Files_Directory checks both files ignoring case") {
    Make_Game_Files_(Path("lower"), "diplomat.lbx", "patch13.lbx");
    std::string missing = "unchanged";
    CHECK(startup::Is_Game_Files_Directory(Utf8_(Path("lower")), &missing));

    Make_Game_Files_(Path("only_diplomat"), "DIPLOMAT.LBX", nullptr);
    CHECK_FALSE(startup::Is_Game_Files_Directory(Utf8_(Path("only_diplomat")), &missing));
    CHECK(missing == "PATCH13.LBX");

    Write_File_(Path("only_patch/PATCH13.LBX"));
    CHECK_FALSE(startup::Is_Game_Files_Directory(Utf8_(Path("only_patch")), &missing));
    CHECK(missing == "DIPLOMAT.LBX");

    CHECK_FALSE(startup::Is_Game_Files_Directory(Utf8_(Path("nope")), &missing));
    CHECK(missing == "DIPLOMAT.LBX");
    CHECK_FALSE(startup::Is_Game_Files_Directory(Utf8_(Path("nope")), nullptr));
}

TEST_CASE_FIXTURE(s_locator_fixture, "Is_Game_Files_Directory requires regular files") {
    fs::create_directories(Path("dirs/DIPLOMAT.LBX"));
    fs::create_directories(Path("dirs/PATCH13.LBX"));
    std::string missing;
    CHECK_FALSE(startup::Is_Game_Files_Directory(Utf8_(Path("dirs")), &missing));
    CHECK(missing == "DIPLOMAT.LBX");
}

TEST_CASE_FIXTURE(s_locator_fixture, "Find_Game_Files_In accepts a plain folder") {
    Make_Game_Files_(Path("plain"));
    fs::path found;
    CHECK(Find_(Path("plain"), &found));
    CHECK(found == Path("plain"));
}

TEST_CASE_FIXTURE(s_locator_fixture, "Find_Game_Files_In uses the folder of a selected file") {
    Make_Game_Files_(Path("plain"), "diplomat.lbx");
    Write_File_(Path("plain/readme.txt"));
    fs::path found;
    CHECK(Find_(Path("plain/diplomat.lbx"), &found));
    CHECK(found == Path("plain"));
    CHECK(Find_(Path("plain/readme.txt"), &found));
    CHECK(found == Path("plain"));

    Make_Game_Files_(Path("GOG/Master of Orion 2.app/Contents/Resources/game"));
    CHECK(Find_(Path("GOG/Master of Orion 2.app/Contents/Resources/game/PATCH13.LBX"), &found));
    CHECK(found == Path("GOG/Master of Orion 2.app/Contents/Resources/game"));

    Write_File_(Path("old/DIPLOMAT.LBX"));
    std::string missing;
    CHECK_FALSE(Find_(Path("old/DIPLOMAT.LBX"), &found, &missing));
    CHECK(missing == "PATCH13.LBX");
    CHECK(found.empty());
}

TEST_CASE_FIXTURE(s_locator_fixture, "Find_Game_Files_In resolves the current GOG layout") {
    Make_Game_Files_(Path("GOG/Master of Orion 2.app/Contents/Resources/game"));
    fs::path found;
    CHECK(Find_(Path("GOG/Master of Orion 2.app"), &found));
    CHECK(found == Path("GOG/Master of Orion 2.app/Contents/Resources/game"));
    CHECK(Find_(Path("GOG"), &found));
    CHECK(found == Path("GOG/Master of Orion 2.app/Contents/Resources/game"));
}

TEST_CASE_FIXTURE(s_locator_fixture, "Linked apps are followed and broken or looping links are harmless") {
    Make_Game_Files_(Path("real/Master of Orion 2.app/Contents/Resources/game"));
    fs::create_directories(Path("apps"));
    std::error_code error;
    fs::create_directory_symlink(Path("real/Master of Orion 2.app"), Path("apps/Master of Orion 2.app"), error);
    if (error) return; // This system cannot create symlinks.
    fs::path found;
    CHECK(Find_(Path("apps"), &found));
    CHECK(found == Path("apps/Master of Orion 2.app/Contents/Resources/game"));

    startup::s_game_files_roots roots;
    roots.application_directories = {Utf8_(Path("apps"))};
    CHECK(Discover_(roots, &found));
    CHECK(found == Path("apps/Master of Orion 2.app/Contents/Resources/game"));

    // A linked boxer folder inside an app works too.
    Make_Game_Files_(Path("boxer/C.harddisk"));
    fs::create_directories(Path("boxapps/Master of Orion II.app/Contents/Resources"));
    fs::create_directory_symlink(Path("boxer"), Path("boxapps/Master of Orion II.app/Contents/Resources/Moo.boxer"), error);
    REQUIRE(!error);
    CHECK(Find_(Path("boxapps"), &found));
    CHECK(found == Path("boxapps/Master of Orion II.app/Contents/Resources/Moo.boxer/C.harddisk"));

    // Dangling and self-referencing links are skipped without failing.
    fs::create_directories(Path("bad"));
    fs::create_directory_symlink(Path("bad/missing"), Path("bad/Gone.app"), error);
    REQUIRE(!error);
    fs::create_directory_symlink(Path("bad/Loop.app"), Path("bad/Loop.app"), error);
    REQUIRE(!error);
    std::string missing;
    CHECK_FALSE(Find_(Path("bad"), &found, &missing));
    CHECK(missing == "DIPLOMAT.LBX");
    roots.application_directories = {Utf8_(Path("bad"))};
    CHECK_FALSE(Discover_(roots, nullptr));
}

TEST_CASE_FIXTURE(s_locator_fixture, "Find_Game_Files_In resolves the Steam boxer layout") {
    Make_Game_Files_(Path("steam") / k_steam_game);
    fs::path found;
    CHECK(Find_(Path("steam/Master of Orion 2"), &found));
    CHECK(found == Path("steam") / k_steam_game);
    CHECK(Find_(Path("steam/Master of Orion 2/Master Of Orion 2.app"), &found));
    CHECK(found == Path("steam") / k_steam_game);
}

TEST_CASE_FIXTURE(s_locator_fixture, "Find_Game_Files_In resolves the old nested boxer layout") {
    const fs::path expected = Path("old/Master of Orion 2.app/Contents/Resources/game/Moo2.boxer/"
                                   "Contents/Resources/C.harddisk");
    Make_Game_Files_(expected);
    fs::path found;
    CHECK(Find_(Path("old/Master of Orion 2.app"), &found));
    CHECK(found == expected);
}

TEST_CASE_FIXTURE(s_locator_fixture, "Find_Game_Files_In ignores unknown subfolders when a known layout matches") {
    Make_Game_Files_(Path("pref/A/deep"));
    Make_Game_Files_(Path("pref/Z.app/Contents/Resources/game"));
    fs::path found;
    CHECK(Find_(Path("pref"), &found));
    CHECK(found == Path("pref/Z.app/Contents/Resources/game"));
}

TEST_CASE_FIXTURE(s_locator_fixture, "Find_Game_Files_In reports the missing file") {
    Make_Game_Files_(Path("half"), "DIPLOMAT.LBX", nullptr);
    std::string missing;
    CHECK_FALSE(Find_(Path("half"), nullptr, &missing));
    CHECK(missing == "PATCH13.LBX");

    fs::create_directories(Path("empty"));
    CHECK_FALSE(Find_(Path("empty"), nullptr, &missing));
    CHECK(missing == "DIPLOMAT.LBX");

    CHECK_FALSE(Find_(Path("does-not-exist"), nullptr, &missing));
    CHECK(missing == "DIPLOMAT.LBX");
}

TEST_CASE("Default_Mac_Game_Files_Roots uses the standard locations") {
    const auto roots = startup::Default_Mac_Game_Files_Roots("/Users/me");
    REQUIRE(roots.application_directories.size() == 2);
    CHECK(roots.application_directories[0] == "/Applications");
    CHECK(roots.application_directories[1] == "/Users/me/Applications");
    CHECK(roots.steam_directory == "/Users/me/Library/Application Support/Steam");
    CHECK(roots.shared_data_directory == "/Users/me/.local/share/orion2re/game");
}

TEST_CASE_FIXTURE(s_locator_fixture, "Discover_Game_Files finds a GOG install by info file or name") {
    Make_Game_Files_(Path("apps/Whatever.app/Contents/Resources/game"));
    Write_File_(Path("apps/Whatever.app/Contents/Resources/goggame-1207661633.info"));
    Make_Game_Files_(Path("apps/Other.app/Contents/Resources/game"));
    startup::s_game_files_roots roots;
    roots.application_directories = {Utf8_(Path("apps"))};
    fs::path found;
    CHECK(Discover_(roots, &found));
    CHECK(found == Path("apps/Whatever.app/Contents/Resources/game"));

    fs::remove_all(Path("apps/Whatever.app"));
    CHECK_FALSE(Discover_(roots, nullptr));

    Make_Game_Files_(Path("apps/master of orion II.app/Contents/Resources/game"));
    CHECK(Discover_(roots, &found));
    CHECK(found == Path("apps/master of orion II.app/Contents/Resources/game"));
}

TEST_CASE_FIXTURE(s_locator_fixture, "Discover_Game_Files finds Steam in the default library") {
    Make_Steam_Library_(Path("steam"));
    Write_File_(Path("steam/steamapps/libraryfolders.vdf"),
                "\"libraryfolders\"\n{\n\t\"0\"\n\t{\n\t\t\"path\"\t\t\"/not/here\"\n\t\t\"apps\" { \"410980\" \"1\" }\n\t}\n}\n");
    startup::s_game_files_roots roots;
    roots.steam_directory = Utf8_(Path("steam"));
    fs::path found;
    CHECK(Discover_(roots, &found));
    CHECK(found == Path("steam") / "steamapps/common" / k_steam_game);
}

TEST_CASE_FIXTURE(s_locator_fixture, "Discover_Game_Files finds Steam without a library file") {
    Make_Steam_Library_(Path("steam"));
    startup::s_game_files_roots roots;
    roots.steam_directory = Utf8_(Path("steam"));
    CHECK(Discover_(roots, nullptr));
}

TEST_CASE_FIXTURE(s_locator_fixture, "Discover_Game_Files finds a secondary Steam library") {
    fs::create_directories(Path("steam/steamapps"));
    Make_Steam_Library_(Path("second"), "Custom Dir");
    Write_File_(Path("second/steamapps/appmanifest_410980.acf"),
                "\"AppState\"\n{\n\t\"appid\"\t\"410980\"\n\t\"installdir\"\t\"Custom Dir\"\n}\n");
    const std::string vdf = "\"libraryfolders\"\n{\n\t\"0\" { \"path\" \"" + Vdf_Escaped_(Utf8_(Path("steam"))) +
        "\" \"apps\" { \"228980\" \"1\" } }\n\t\"1\" { \"path\" \"" + Vdf_Escaped_(Utf8_(Path("second"))) +
        "\" \"apps\" { \"410980\" \"123\" } }\n}\n";
    Write_File_(Path("steam/steamapps/libraryfolders.vdf"), vdf.c_str());
    startup::s_game_files_roots roots;
    roots.steam_directory = Utf8_(Path("steam"));
    fs::path found;
    CHECK(Discover_(roots, &found));
    CHECK(found == Path("second/steamapps/common/Custom Dir/Master Of Orion 2.app/Contents/Resources/"
                        "Master Of Orion 2.boxer/C.harddisk"));
}

TEST_CASE_FIXTURE(s_locator_fixture, "Discover_Game_Files handles escapes, comments and the legacy path form") {
    fs::create_directories(Path("steam/steamapps"));
    Make_Steam_Library_(Path("legacy"));
    const std::string vdf = "// comment\n\"libraryfolders\" { \"contentstatsid\" \"1\" \"1\" \"" +
        Vdf_Escaped_(Utf8_(Path("legacy"))) + "\" }\n";
    Write_File_(Path("steam/steamapps/libraryfolders.vdf"), vdf.c_str());
    startup::s_game_files_roots roots;
    roots.steam_directory = Utf8_(Path("steam"));
    CHECK(Discover_(roots, nullptr));
}

TEST_CASE_FIXTURE(s_locator_fixture, "Discover_Game_Files tolerates a library path that does not exist") {
    fs::create_directories(Path("steam/steamapps"));
    Write_File_(Path("steam/steamapps/libraryfolders.vdf"),
                "\"libraryfolders\" { \"0\" { \"path\" \"/definitely/not/here\" } }");
    startup::s_game_files_roots roots;
    roots.steam_directory = Utf8_(Path("steam"));
    CHECK_FALSE(Discover_(roots, nullptr));
}

TEST_CASE_FIXTURE(s_locator_fixture, "Discover_Game_Files skips libraries whose apps omit the game") {
    fs::create_directories(Path("steam/steamapps"));
    Make_Steam_Library_(Path("skipped"));
    const std::string vdf = "\"libraryfolders\" { \"0\" { \"path\" \"" + Vdf_Escaped_(Utf8_(Path("skipped"))) +
        "\" \"apps\" { \"220\" \"5\" } } }";
    Write_File_(Path("steam/steamapps/libraryfolders.vdf"), vdf.c_str());
    startup::s_game_files_roots roots;
    roots.steam_directory = Utf8_(Path("steam"));
    CHECK_FALSE(Discover_(roots, nullptr));
}

TEST_CASE_FIXTURE(s_locator_fixture, "Discover_Game_Files survives truncated and garbage manifests") {
    Make_Steam_Library_(Path("steam"));
    // Explicit lengths: the last entry has a NUL byte followed by more text.
    const std::string_view garbage[] = {
        "", "\"libraryfolders\" {", "\"libraryfolders\" { \"0\" { \"path\" \"unterminated",
        "}}}}{{{{ \"\"\"", "\"libraryfolders\" { \"0\" { \"path\" \"/x\\", std::string_view("\x01\x02\xff\xfe\x00 garbage", 13),
    };
    for (const std::string_view text : garbage) {
        Write_File_(Path("steam/steamapps/libraryfolders.vdf"), text.data(), text.size());
        Write_File_(Path("steam/steamapps/appmanifest_410980.acf"), text.data(), text.size());
        CHECK(fs::file_size(Path("steam/steamapps/libraryfolders.vdf")) == text.size());
        startup::s_game_files_roots roots;
        roots.steam_directory = Utf8_(Path("steam"));
        fs::path found;
        CHECK(Discover_(roots, &found));
        CHECK(found == Path("steam") / "steamapps/common" / k_steam_game);
    }
}

TEST_CASE_FIXTURE(s_locator_fixture, "Discover_Game_Files survives deeply nested manifests") {
    Make_Steam_Library_(Path("steam"));
    std::string nested;
    for (int index = 0; index < 150000; ++index) nested += "\"a\" {";
    Write_File_(Path("steam/steamapps/libraryfolders.vdf"), nested.c_str());
    startup::s_game_files_roots roots;
    roots.steam_directory = Utf8_(Path("steam"));
    CHECK(Discover_(roots, nullptr));
}

TEST_CASE_FIXTURE(s_locator_fixture, "Discover_Game_Files rejects hostile installdir values") {
    // Each value would resolve to a valid fake game if it were accepted.
    const std::string absolute_game = Utf8_(Path("abs_game"));
    Make_Game_Files_(Path("abs_game"));
    Make_Game_Files_(Path("steam/steamapps/escape"));                   // ../escape
    Make_Game_Files_(Path("steam/steamapps/Evil.app/Contents/Resources/game")); // ..
    Make_Game_Files_(Path("steam/steamapps/common"));                   // .
    Make_Game_Files_(Path("steam/steamapps/common/a/b"));               // a/b
    Make_Game_Files_(Path("steam/steamapps/common") / "a\\b");          // a\b (a literal name on POSIX)
    const std::string hostile[] = {"../escape", "..", ".", "a/b", "a\\\\b", Vdf_Escaped_(absolute_game)};
    for (const std::string& installdir : hostile) {
        const std::string acf = "\"AppState\" { \"installdir\" \"" + installdir + "\" }";
        Write_File_(Path("steam/steamapps/appmanifest_410980.acf"), acf.c_str());
        startup::s_game_files_roots roots;
        roots.steam_directory = Utf8_(Path("steam"));
        INFO("installdir: " << installdir);
        CHECK_FALSE(Discover_(roots, nullptr));
    }
}

TEST_CASE_FIXTURE(s_locator_fixture, "Discover_Game_Files considers at most 64 Steam libraries") {
    fs::create_directories(Path("steam/steamapps"));
    std::string vdf = "\"libraryfolders\" {\n";
    for (int index = 1; index <= 70; ++index) {
        vdf += "\"" + std::to_string(index) + "\" { \"path\" \"" + Vdf_Escaped_(Utf8_(Path("lib"))) + "/" +
            std::to_string(index) + "\" }\n";
    }
    vdf += "}\n";
    Write_File_(Path("steam/steamapps/libraryfolders.vdf"), vdf.c_str());
    startup::s_game_files_roots roots;
    roots.steam_directory = Utf8_(Path("steam"));

    Make_Steam_Library_(Path("lib/70"));
    CHECK_FALSE(Discover_(roots, nullptr));
    Make_Steam_Library_(Path("lib/60"));
    CHECK(Discover_(roots, nullptr));
}

TEST_CASE_FIXTURE(s_locator_fixture, "Find_Game_Files_In accepts an app selection with a trailing slash") {
    Make_Game_Files_(Path("GOG/Master of Orion 2.app/Contents/Resources/game"));
    fs::path found;
    CHECK(Find_(Utf8_(Path("GOG/Master of Orion 2.app")) + "/", &found));
    CHECK(found == Path("GOG/Master of Orion 2.app/Contents/Resources/game"));
}

TEST_CASE_FIXTURE(s_locator_fixture, "Discover_Game_Files falls back to the default installdir for a damaged manifest") {
    Make_Steam_Library_(Path("steam"));
    Write_File_(Path("steam/steamapps/appmanifest_410980.acf"), "\"AppState\" { \"installdir\"");
    startup::s_game_files_roots roots;
    roots.steam_directory = Utf8_(Path("steam"));
    CHECK(Discover_(roots, nullptr));
}

TEST_CASE_FIXTURE(s_locator_fixture, "Discover_Game_Files caps manifest reads at 1 MiB") {
    Make_Steam_Library_(Path("steam"), "Late");
    std::string acf = "\"AppState\" { \"pad\" \"";
    acf.append(1024 * 1024, 'x');
    acf += "\" \"installdir\" \"Late\" }";
    Write_File_(Path("steam/steamapps/appmanifest_410980.acf"), acf.c_str());
    startup::s_game_files_roots roots;
    roots.steam_directory = Utf8_(Path("steam"));
    CHECK_FALSE(Discover_(roots, nullptr));
}

TEST_CASE_FIXTURE(s_locator_fixture, "Discover_Game_Files prefers GOG, then Steam, then shared data") {
    Make_Game_Files_(Path("apps/Master of Orion 2.app/Contents/Resources/game"));
    Make_Steam_Library_(Path("steam"));
    Make_Game_Files_(Path("shared"));
    startup::s_game_files_roots roots;
    roots.application_directories = {Utf8_(Path("apps"))};
    roots.steam_directory = Utf8_(Path("steam"));
    roots.shared_data_directory = Utf8_(Path("shared"));
    fs::path found;
    CHECK(Discover_(roots, &found));
    CHECK(found == Path("apps/Master of Orion 2.app/Contents/Resources/game"));

    fs::remove_all(Path("apps"));
    CHECK(Discover_(roots, &found));
    CHECK(found == Path("steam") / "steamapps/common" / k_steam_game);

    fs::remove_all(Path("steam"));
    CHECK(Discover_(roots, &found));
    CHECK(found == Path("shared"));

    fs::remove_all(Path("shared"));
    CHECK_FALSE(Discover_(roots, &found));
}


TEST_CASE_FIXTURE(s_locator_fixture, "Find_Game_Files_In does not search beyond the known layouts") {
    Make_Game_Files_(Path("buried/a/b/c"));
    Make_Game_Files_(Path("buried/Some.app/Contents/Resources/other/game"));
    Make_Game_Files_(Path("buried/Some.app/Contents/game"));
    std::string missing;
    CHECK_FALSE(Find_(Path("buried"), nullptr, &missing));
    CHECK(missing == "DIPLOMAT.LBX");
}
