#include "pch.h"

#include <chrono>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <vector>

#include "doctest/doctest.h"
#include "standalone_game_files.h"

namespace {
    namespace fs = std::filesystem;

    struct s_standalone_fixture {
        fs::path root;

        s_standalone_fixture() {
            root = fs::temp_directory_path() / ("orion2re-standalone-" +
                std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()));
            std::error_code error;
            fs::create_directories(root, error);
            root = fs::canonical(root, error);
            DOCTEST_REQUIRE(!error);
            fs::create_directories(root / "config", error);
            DOCTEST_REQUIRE(!error);
        }

        ~s_standalone_fixture() {
            std::error_code error;
            fs::remove_all(root, error);
        }

        fs::path Path(const char* relative) const { return root / relative; }
        std::string Config() const { return Utf8_(root / "config") + "/"; }

        static std::string Utf8_(const fs::path& path) {
            const auto text = path.u8string();
            return std::string(text.begin(), text.end());
        }
    };

    void Write_File_(const fs::path& path, const std::string& contents = "x") {
        std::error_code error;
        fs::create_directories(path.parent_path(), error);
        std::ofstream output(path, std::ios::binary);
        DOCTEST_REQUIRE(output.good());
        output << contents;
    }

    std::string Read_File_(const fs::path& path) {
        std::ifstream input(path, std::ios::binary);
        return std::string(std::istreambuf_iterator<char>(input), std::istreambuf_iterator<char>());
    }

    // Results come back normalized with the platform's separators, so folders are compared as paths.
    bool Is_Folder_(const std::string& text, const fs::path& expected) {
        return fs::path(std::u8string(text.begin(), text.end())) == expected;
    }

    // The folder in game-folder.txt, without its line end.
    std::string Remembered_Folder_(const fs::path& config_directory) {
        std::string text = Read_File_(config_directory / "game-folder.txt");
        if (!text.empty() && text.back() == '\n') text.pop_back();
        return text;
    }

    void Make_Game_Files_(const fs::path& directory) {
        Write_File_(directory / "DIPLOMAT.LBX");
        Write_File_(directory / "PATCH13.LBX");
    }

    // A GOG install that Discover_Game_Files finds through the application directory.
    startup::s_game_files_roots Make_Gog_Roots_(const s_standalone_fixture& fixture, const char* app) {
        Make_Game_Files_(fixture.Path("apps") / app / "Contents/Resources/game");
        Write_File_(fixture.Path("apps") / app / "Contents/Resources/goggame-1207661633.info");
        startup::s_game_files_roots roots;
        roots.application_directories = {s_standalone_fixture::Utf8_(fixture.Path("apps"))};
        return roots;
    }
} // namespace

TEST_CASE_FIXTURE(s_standalone_fixture, "Game folder round trips through the config folder") {
    std::string error;
    const std::string folder = Utf8_(Path("Games/Orion"));
    CHECK(startup::Save_Game_Folder(Config(), folder, &error));
    CHECK(Read_File_(Path("config/game-folder.txt")) == folder + "\n");
    std::string directory;
    CHECK(startup::Load_Game_Folder(Config(), &directory));
    CHECK(directory == folder);
    CHECK_FALSE(fs::exists(Path("config/game-folder.txt.tmp")));
}

TEST_CASE_FIXTURE(s_standalone_fixture, "Game folder keeps spaces and unicode") {
    const std::string folder = Utf8_(Path("Spiele")) + "/Meister von Orion \xC3\xA4\xE2\x80\x94\xE6\x97\xA5/C.harddisk";
    std::string error;
    CHECK(startup::Save_Game_Folder(Config(), folder, &error));
    std::string directory;
    CHECK(startup::Load_Game_Folder(Config(), &directory));
    CHECK(directory == folder);
}

TEST_CASE_FIXTURE(s_standalone_fixture, "Saving replaces an earlier folder and reports a missing config folder") {
    std::string error;
    const std::string one = Utf8_(Path("one"));
    const std::string two = Utf8_(Path("two"));
    CHECK(startup::Save_Game_Folder(Config(), one, &error));
    CHECK(startup::Save_Game_Folder(Config(), two, &error));
    std::string directory;
    CHECK(startup::Load_Game_Folder(Config(), &directory));
    CHECK(directory == two);

    error.clear();
    CHECK_FALSE(startup::Save_Game_Folder(Utf8_(Path("missing")) + "/", one, &error));
    CHECK_FALSE(error.empty());
    CHECK_FALSE(fs::exists(Path("missing")));
}

TEST_CASE_FIXTURE(s_standalone_fixture, "A failed replace reports the error and leaves no temporary file") {
    // A non-empty folder cannot be replaced by a file.
    fs::create_directories(Path("config/game-folder.txt/inside"));
    std::string error;
    CHECK_FALSE(startup::Save_Game_Folder(Config(), Utf8_(Path("one")), &error));
    CHECK_FALSE(error.empty());
    CHECK_FALSE(fs::exists(Path("config/game-folder.txt.tmp")));
    CHECK(fs::is_directory(Path("config/game-folder.txt/inside")));
}

TEST_CASE_FIXTURE(s_standalone_fixture, "Unusable remembered files count as nothing remembered") {
    std::string directory;
    CHECK_FALSE(startup::Load_Game_Folder(Config(), &directory));

    const char* const bad_contents[] = {"", "\n", "relative/path\n", "/one\n/two\n", "/one\n\n"};
    for (const char* contents : bad_contents) {
        CAPTURE(contents);
        Write_File_(Path("config/game-folder.txt"), contents);
        CHECK_FALSE(startup::Load_Game_Folder(Config(), &directory));
    }
    Write_File_(Path("config/game-folder.txt"), Utf8_(Path("a")) + std::string(8192, 'a'));
    CHECK_FALSE(startup::Load_Game_Folder(Config(), &directory));

    const std::string fine = Utf8_(Path("fine"));
    Write_File_(Path("config/game-folder.txt"), fine + "\r\n");
    CHECK_FALSE(startup::Load_Game_Folder(Config(), &directory));
    Write_File_(Path("config/game-folder.txt"), fine);
    CHECK(startup::Load_Game_Folder(Config(), &directory));
    CHECK(directory == fine);
}

TEST_CASE_FIXTURE(s_standalone_fixture, "A remembered folder that still works is used without discovery") {
    Make_Game_Files_(Path("remembered"));
    std::string error;
    REQUIRE(startup::Save_Game_Folder(Config(), Utf8_(Path("remembered")), &error));
    const startup::s_game_files_roots roots = Make_Gog_Roots_(*this, "Other.app");

    std::string directory;
    bool remembered = false;
    CHECK(startup::Resolve_Standalone_Game_Files(Config(), roots, &directory, &remembered));
    CHECK(Is_Folder_(directory, Path("remembered")));
    CHECK(remembered);
}

TEST_CASE_FIXTURE(s_standalone_fixture, "A stale remembered folder falls through to discovery and is replaced") {
    std::string error;
    REQUIRE(startup::Save_Game_Folder(Config(), Utf8_(Path("gone")), &error));
    const startup::s_game_files_roots roots = Make_Gog_Roots_(*this, "Whatever.app");

    std::string directory;
    bool remembered = true;
    CHECK(startup::Resolve_Standalone_Game_Files(Config(), roots, &directory, &remembered));
    CHECK(Is_Folder_(directory, Path("apps/Whatever.app/Contents/Resources/game")));
    CHECK_FALSE(remembered);
    std::string saved;
    CHECK(startup::Load_Game_Folder(Config(), &saved));
    CHECK(saved == directory);
}

TEST_CASE_FIXTURE(s_standalone_fixture, "A discovery result is remembered") {
    const startup::s_game_files_roots roots = Make_Gog_Roots_(*this, "Whatever.app");
    std::string directory;
    CHECK(startup::Resolve_Standalone_Game_Files(Config(), roots, &directory, nullptr));
    std::string saved;
    CHECK(startup::Load_Game_Folder(Config(), &saved));
    CHECK(saved == directory);
}

TEST_CASE_FIXTURE(s_standalone_fixture, "Nothing found leaves a stale remembered folder alone") {
    std::string error;
    REQUIRE(startup::Save_Game_Folder(Config(), Utf8_(Path("gone")), &error));
    startup::s_game_files_roots roots;
    roots.application_directories = {Utf8_(Path("apps"))};

    std::string directory = "untouched";
    CHECK_FALSE(startup::Resolve_Standalone_Game_Files(Config(), roots, &directory, nullptr));
    CHECK(directory == "untouched");
    CHECK(Read_File_(Path("config/game-folder.txt")) == Utf8_(Path("gone")) + "\n");
}

TEST_CASE_FIXTURE(s_standalone_fixture, "A failed save does not hide a discovered folder") {
    const startup::s_game_files_roots roots = Make_Gog_Roots_(*this, "Whatever.app");
    std::string directory;
    CHECK(startup::Resolve_Standalone_Game_Files(Utf8_(Path("missing")) + "/", roots, &directory, nullptr));
    CHECK(Is_Folder_(directory, Path("apps/Whatever.app/Contents/Resources/game")));
}

namespace {
    // Scripted player: each Choose answers with the next selection, and an empty one is Cancel.
    struct s_script {
        std::vector<std::string> selections;
        std::vector<bool> asks;
        std::vector<std::string> messages;
        size_t choose_calls = 0;
    };

    bool Scripted_Ask_(void* userdata, const std::string& message) {
        s_script* script = static_cast<s_script*>(userdata);
        script->messages.push_back(message);
        const size_t index = script->messages.size() - 1;
        return index >= script->asks.size() || script->asks[index];
    }

    bool Scripted_Choose_(void* userdata, std::string* selection) {
        s_script* script = static_cast<s_script*>(userdata);
        const size_t index = script->choose_calls++;
        if (index >= script->selections.size() || script->selections[index].empty()) return false;
        *selection = script->selections[index];
        return true;
    }

    startup::s_game_files_prompts Prompts_(s_script* script) {
        return {script, Scripted_Ask_, Scripted_Choose_};
    }
} // namespace

TEST_CASE_FIXTURE(s_standalone_fixture, "A good first choice is returned and remembered") {
    Make_Game_Files_(Path("game"));
    s_script script{{Utf8_(Path("game"))}};
    const startup::s_game_files_prompts prompts = Prompts_(&script);

    std::string directory;
    CHECK(startup::Choose_Standalone_Game_Files(Config(), &prompts, &directory));
    CHECK(Is_Folder_(directory, Path("game")));
    CHECK(Is_Folder_(Remembered_Folder_(Path("config")), Path("game")));
    REQUIRE(script.messages.size() == 1);
    CHECK(script.messages[0].find("1.31") != std::string::npos);
    CHECK(script.messages[0].find("GOG or Steam") != std::string::npos);
}

TEST_CASE_FIXTURE(s_standalone_fixture, "A bad choice is explained and the player chooses again") {
    Write_File_(Path("wrong/readme.txt"));
    Make_Game_Files_(Path("game"));
    s_script script{{Utf8_(Path("wrong")), Utf8_(Path("game"))}};
    const startup::s_game_files_prompts prompts = Prompts_(&script);

    std::string directory;
    CHECK(startup::Choose_Standalone_Game_Files(Config(), &prompts, &directory));
    CHECK(Is_Folder_(directory, Path("game")));
    CHECK(script.choose_calls == 2);
    REQUIRE(script.messages.size() == 2);
    CHECK(script.messages[1].find("DIPLOMAT.LBX") != std::string::npos);
    CHECK(script.messages[1].find("app or folder") != std::string::npos);
    CHECK(script.messages[1].find("patch") == std::string::npos);
    CHECK(Is_Folder_(Remembered_Folder_(Path("config")), Path("game")));
}

TEST_CASE_FIXTURE(s_standalone_fixture, "Choosing a game file stands for its folder") {
    Make_Game_Files_(Path("game"));
    s_script script{{Utf8_(Path("game/DIPLOMAT.LBX"))}};
    const startup::s_game_files_prompts prompts = Prompts_(&script);

    std::string directory;
    CHECK(startup::Choose_Standalone_Game_Files(Config(), &prompts, &directory));
    CHECK(Is_Folder_(directory, Path("game")));
    CHECK(script.choose_calls == 1);
    CHECK(Is_Folder_(Remembered_Folder_(Path("config")), Path("game")));
}

TEST_CASE_FIXTURE(s_standalone_fixture, "A game without the 1.31 patch says so") {
    Write_File_(Path("old/DIPLOMAT.LBX"));
    Make_Game_Files_(Path("game"));
    s_script script{{Utf8_(Path("old")), Utf8_(Path("game"))}};
    const startup::s_game_files_prompts prompts = Prompts_(&script);

    std::string directory;
    CHECK(startup::Choose_Standalone_Game_Files(Config(), &prompts, &directory));
    REQUIRE(script.messages.size() == 2);
    CHECK(script.messages[1].find("1.31 patch") != std::string::npos);
    CHECK(script.messages[1].find("PATCH13.LBX") != std::string::npos);
}

TEST_CASE_FIXTURE(s_standalone_fixture, "Quitting at the explanation never opens the chooser") {
    s_script script{{}, {false}};
    const startup::s_game_files_prompts prompts = Prompts_(&script);

    std::string directory = "untouched";
    CHECK_FALSE(startup::Choose_Standalone_Game_Files(Config(), &prompts, &directory));
    CHECK(script.choose_calls == 0);
    CHECK(directory == "untouched");
    CHECK_FALSE(fs::exists(Path("config/game-folder.txt")));
}

TEST_CASE_FIXTURE(s_standalone_fixture, "Cancelling the first chooser remembers nothing") {
    s_script script{{""}};
    const startup::s_game_files_prompts prompts = Prompts_(&script);

    std::string directory = "untouched";
    CHECK_FALSE(startup::Choose_Standalone_Game_Files(Config(), &prompts, &directory));
    CHECK(script.messages.size() == 1);
    CHECK(directory == "untouched");
    CHECK_FALSE(fs::exists(Path("config/game-folder.txt")));
}

TEST_CASE_FIXTURE(s_standalone_fixture, "Cancelling after a bad choice ends the flow") {
    Write_File_(Path("wrong/readme.txt"));
    s_script script{{Utf8_(Path("wrong")), ""}};
    const startup::s_game_files_prompts prompts = Prompts_(&script);

    std::string directory;
    CHECK_FALSE(startup::Choose_Standalone_Game_Files(Config(), &prompts, &directory));
    CHECK(script.choose_calls == 2);
    CHECK_FALSE(fs::exists(Path("config/game-folder.txt")));
}

TEST_CASE_FIXTURE(s_standalone_fixture, "Quitting at the problem message ends the flow") {
    Write_File_(Path("wrong/readme.txt"));
    s_script script{{Utf8_(Path("wrong")), Utf8_(Path("wrong"))}, {true, false}};
    const startup::s_game_files_prompts prompts = Prompts_(&script);

    std::string directory;
    CHECK_FALSE(startup::Choose_Standalone_Game_Files(Config(), &prompts, &directory));
    CHECK(script.choose_calls == 1);
    CHECK(script.messages.size() == 2);
}

TEST_CASE_FIXTURE(s_standalone_fixture, "Choosing the app resolves to its game folder") {
    Make_Gog_Roots_(*this, "Master of Orion 2.app");
    s_script script{{Utf8_(Path("apps/Master of Orion 2.app"))}};
    const startup::s_game_files_prompts prompts = Prompts_(&script);

    std::string directory;
    CHECK(startup::Choose_Standalone_Game_Files(Config(), &prompts, &directory));
    CHECK(Is_Folder_(directory, Path("apps/Master of Orion 2.app/Contents/Resources/game")));
    CHECK(Read_File_(Path("config/game-folder.txt")) == directory + "\n");
}

TEST_CASE_FIXTURE(s_standalone_fixture, "A failed save does not lose a good choice") {
    Make_Game_Files_(Path("game"));
    s_script script{{Utf8_(Path("game"))}};
    const startup::s_game_files_prompts prompts = Prompts_(&script);

    std::string directory;
    CHECK(startup::Choose_Standalone_Game_Files(Utf8_(Path("missing")) + "/", &prompts, &directory));
    CHECK(Is_Folder_(directory, Path("game")));
}
